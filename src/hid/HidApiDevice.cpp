#include "HidApiDevice.h"
#include "HidApiLock.h"

#include <hidapi.h>
#include <limits>
#include <memory>
#include <stdexcept>

namespace {
struct HidRuntime {
    bool ready = [] { const auto lock = hidApiLock(); return hid_init() == 0; }();
    ~HidRuntime() { const auto lock = hidApiLock(); if (ready) hid_exit(); }
};

bool initializeHid()
{
    // One process-wide lifetime, established before any wrapper completes
    // construction: destroying one device cannot shut down another's HIDAPI.
    static HidRuntime runtime;
    return runtime.ready;
}
}

HidApiDevice::HidApiDevice() : initialized_(initializeHid()) {}

HidApiDevice::~HidApiDevice()
{
    close();
}

bool HidApiDevice::open(std::uint16_t vendorId, std::uint16_t productId)
{
    close();
    if (!initialized_) return false;
    const auto lock = hidApiLock();
    handle_ = hid_open(vendorId, productId, nullptr);
    return isOpen();
}

std::vector<HidDescriptor> HidApiDevice::enumerate(std::uint16_t vendorId, std::uint16_t productId)
{
    if (!initializeHid()) throw std::runtime_error("HIDAPI initialization failed");
    const auto lock = hidApiLock(); // Until hid_error() below is read.
    std::unique_ptr<hid_device_info, decltype(&hid_free_enumeration)> list(
        hid_enumerate(vendorId, productId), hid_free_enumeration);
    if (!list) {
        if (vendorId || productId) return {}; // hidapi reports "no such device" as an error too.
        const auto error = hid_error(nullptr);
        if (error && *error) throw std::runtime_error("HID enumeration failed");
        return {};
    }
    std::vector<HidDescriptor> result;
    for (auto* item = list.get(); item; item = item->next) {
        // Unaddressable entries cannot become selectable endpoints.
        if (!item->path || !*item->path) continue;
        HidDescriptor descriptor;
        descriptor.path = item->path;
        descriptor.vendorId = item->vendor_id;
        descriptor.productId = item->product_id;
        descriptor.usagePage = item->usage_page;
        descriptor.usage = item->usage;
        descriptor.interfaceNumber = item->interface_number;
        if (item->manufacturer_string) descriptor.manufacturer = item->manufacturer_string;
        if (item->product_string) descriptor.product = item->product_string;
        result.push_back(std::move(descriptor));
    }
    return result;
}

std::vector<std::uint8_t> HidApiDevice::reportDescriptor(const std::string& path)
{
    if (!initializeHid() || path.empty() || path.find('\0') != std::string::npos) return {};
    std::unique_ptr<hid_device, decltype(&hid_close)> handle([&] { const auto lock = hidApiLock(); return hid_open_path(path.c_str()); }(), hid_close);
    if (!handle) return {};
    std::vector<std::uint8_t> descriptor(HID_API_MAX_REPORT_DESCRIPTOR_SIZE);
    const int length = hid_get_report_descriptor(handle.get(), descriptor.data(), descriptor.size());
    if (length <= 0) return {};
    descriptor.resize(static_cast<std::size_t>(length));
    return descriptor;
}

bool HidApiDevice::openPath(const std::string& path)
{
    close();
    if (!initialized_ || path.empty() || path.find('\0') != std::string::npos) return false;
    const auto lock = hidApiLock();
    handle_ = hid_open_path(path.c_str());
    return isOpen();
}

void HidApiDevice::close()
{
    if (handle_) {
        hid_close(handle_);
        handle_ = nullptr;
    }
}

bool HidApiDevice::isOpen() const
{
    return handle_ != nullptr;
}

bool HidApiDevice::sendFeatureReport(const std::uint8_t* report, std::size_t length)
{
    if (!handle_ || !report || length == 0 ||
        length > static_cast<std::size_t>(std::numeric_limits<int>::max())) return false;
    return hid_send_feature_report(handle_, report, length) == static_cast<int>(length);
}

bool HidApiDevice::writeOutputReport(const std::uint8_t* report, std::size_t length)
{
    if (!handle_ || !report || length == 0 || length > static_cast<std::size_t>(std::numeric_limits<int>::max())) return false;
    // Windows hidapi pads a report shorter than the device's output report length and returns the
    // padded size; that is a complete write, not a failure (audit 2026-11-14, HP Omen 58-byte reports).
    return hid_write(handle_, report, length) >= static_cast<int>(length);
}

std::size_t HidApiDevice::getFeatureReport(std::uint8_t* buffer, std::size_t length)
{
    if (!handle_ || !buffer || length == 0 ||
        length > static_cast<std::size_t>(std::numeric_limits<int>::max())) return 0;
    const int result = hid_get_feature_report(handle_, buffer, length);
    return result > 0 ? static_cast<std::size_t>(result) : 0;
}

std::size_t HidApiDevice::readInputReport(std::uint8_t* buffer, std::size_t length)
{
    if (!handle_ || !buffer || length == 0 ||
        length > static_cast<std::size_t>(std::numeric_limits<int>::max())) return 0;
    // Bounded wait: a device that never answers must not hang the caller
    // forever, unlike hidapi's default blocking hid_read().
    const int result = hid_read_timeout(handle_, buffer, length, 1000);
    return result > 0 ? static_cast<std::size_t>(result) : 0;
}

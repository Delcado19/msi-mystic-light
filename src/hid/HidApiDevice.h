#pragma once

#include "IHidDevice.h"
#include <string>
#include <vector>

struct HidDescriptor {
    std::string path;
    std::uint16_t vendorId = 0, productId = 0;
    int usagePage = -1, usage = -1, interfaceNumber = -1;
    std::wstring manufacturer, product;
};

struct hid_device_;

class HidApiDevice final : public IHidDevice {
public:
    HidApiDevice();
    ~HidApiDevice() override;
    // Each wrapper owns one handle; copying would close it twice.
    HidApiDevice(const HidApiDevice&) = delete;
    HidApiDevice& operator=(const HidApiDevice&) = delete;

    bool open(std::uint16_t vendorId, std::uint16_t productId) override;
    // Discovery copies descriptors and never opens a device or sends reports.
    // Nonzero IDs limit the USB string reads to that product; 0, 0 reads the strings of every HID device.
    static std::vector<HidDescriptor> enumerate(std::uint16_t vendorId = 0, std::uint16_t productId = 0);
    // Missing-hardware assistant only, for the one device the user picked: opens the path, reads the report
    // descriptor and closes it again. No report is sent: the linked hidapi 0.14.0 Windows backend only calls
    // HidD_GetPreparsedData and rebuilds the descriptor from it (hid.c read 2026-12-06; that the rebuild helper
    // does no device I/O is inferred, hidapi_descriptor_reconstruct.c not read). Empty when it cannot be read.
    static std::vector<std::uint8_t> reportDescriptor(const std::string& path);
    // Use the exact enumerated path after interface/profile selection.
    bool openPath(const std::string& path);
    void close() override;
    bool isOpen() const override;
    bool writeOutputReport(const std::uint8_t* report, std::size_t length) override;
    bool sendFeatureReport(const std::uint8_t* report, std::size_t length) override;
    std::size_t getFeatureReport(std::uint8_t* buffer, std::size_t length) override;
    std::size_t readInputReport(std::uint8_t* buffer, std::size_t length) override;

private:
    hid_device_* handle_ = nullptr;
    bool initialized_;
};

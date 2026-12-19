// SPDX-License-Identifier: GPL-2.0-or-later
// ASUS motherboards with a USB Aura controller: live colors on the ARGB headers only.
// Derived from OpenRGB (see protocol/AsusAuraUsbProtocol.h). Never run on real hardware by us; sources, limits and
// left-out commands: docs/ASUS_AURA_USB_PROTOCOL.md.
#include "modules/IDriverModule.h"
#include "protocol/AsusAuraUsbProtocol.h"
#include <QObject>
#include <QSet>
#include <optional>

namespace {
using namespace AsusAuraUsb;

bool numberEquals(const QJsonValue& value, int expected)
{
    return value.isDouble() && value.toDouble() == expected;
}

class AsusAuraUsbDriver final : public IDriver {
public:
    AsusAuraUsbDriver(IHidDevice& transport, const DeviceProfile& profile) : transport_(transport)
    {
        for (const auto& channel : profile.channels) channels_.insert(channel.id, channel);
    }

    bool setNativeMode(const QString&, const NativeEffect&) override { return false; }

    bool pushColors(const QString& id, const QVector<RgbColor>& colors) override
    {
        if (!transport_.isOpen()) return invalidate();
        const auto channel = channels_.constFind(id);
        if (channel == channels_.cend() || colors.isEmpty() || colors.size() > channel->maxLeds) return false;
        if (!config_ && !readConfig()) return invalidate();
        const int header = channel->address.value("header").toInt();
        if (colors.size() > config_->leds[std::size_t(header)]) return false; // Also every header the board does not have.
        if (!direct_.contains(header)) {
            // Only the channel ASUS's own lookup names, so onboard LEDs and other headers keep their effect.
            // Without a usable answer switch every channel as SignalRGB does (owner decision 2026-12-19): the other
            // sources number the channels differently, but always inside 0..headers.
            const int channel = effects_[std::size_t(header)];
            for (int effect = channel < 0 ? 0 : channel; effect <= (channel < 0 ? config_->headers : channel); ++effect)
                if (!write(DirectMode(effect))) return invalidate();
            direct_.insert(header);
        }
        std::vector<Color> strip;
        strip.reserve(std::size_t(colors.size()));
        for (const auto& color : colors) strip.push_back({color.r, color.g, color.b});
        for (const auto& report : StripReports(header, strip)) if (!write(report)) return invalidate();
        return true;
    }

private:
    bool write(const Report& report) { return transport_.writeOutputReport(report.data(), report.size()); }
    template <typename Matches>
    bool ask(const Report& request, Report& reply, Matches matches)
    {
        if (!write(request)) return false;
        // Skip a few unrelated reports. A read without any answer ends the search (the transport waits one second).
        for (int attempt = 0; attempt < 8; ++attempt) {
            reply = {};
            const auto length = transport_.readInputReport(reply.data(), reply.size());
            if (length == 0) return false;
            if (length >= 40 && matches(reply)) return true;
        }
        return false;
    }
    // The controller only answers after a request, so this one report is sent before it is identified.
    bool readConfig()
    {
        Report reply{};
        Config config;
        if (!ask(ConfigRequest(), reply, IsConfigReply) || !ParseConfig(reply, config)) return false;
        config_ = config;
        readEffectChannels();
        return true;
    }
    // Same order as ASUS's component. Headers it does not resolve stay at -1.
    void readEffectChannels()
    {
        effects_.fill(-1);
        std::array<int, MaxHeaders> firstSlot; firstSlot.fill(-1);
        Report reply{};
        const auto query = [&](const Report& request) {
            return ask(request, reply, [&](const Report& answer) { return IsReplyTo(request, answer); });
        };
        for (int slot = 0, count = config_->slotCount; slot < count; ++slot) {
            if (!query(SlotRequest(slot))) return;
            if (!SlotUsed(reply)) { if (count < MaxSlots) ++count; continue; } // Not part of the reported count
            const int header = SlotHeader(reply);
            if (header >= 0 && firstSlot[std::size_t(header)] < 0) firstSlot[std::size_t(header)] = slot;
        }
        bool found = false;
        for (int group = 0, count = config_->groupCount; group < count; ++group) {
            if (!query(GroupRequest(group))) { effects_.fill(-1); return; }
            const int members = GroupSlots(reply);
            for (std::size_t header = 0; header < firstSlot.size(); ++header)
                if (firstSlot[header] >= 0 && effects_[header] < 0 && (members >> firstSlot[header] & 1)) effects_[header] = group;
            // Empty groups before the first used one are not part of the reported count.
            found = found || members != 0;
            if (!found && count < MaxSlots) ++count;
        }
    }
    bool invalidate() { config_.reset(); direct_.clear(); return false; }

    IHidDevice& transport_;
    QMap<QString, ChannelProfile> channels_;
    std::optional<Config> config_;
    std::array<int, MaxHeaders> effects_{}; // Effect channel per header, -1 = unknown
    QSet<int> direct_;                      // Headers already switched to live colors
};
}

class AsusAuraUsbModule final : public QObject, public IDriverModule {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID DRIVER_MODULE_IID FILE "module.json")
    Q_INTERFACES(IDriverModule)
public:
    bool acceptsProfile(const DeviceProfile& profile, QString* error) const override
    {
        const auto reject = [error](const QString& reason) { if (error) *error = reason; return false; };
        if (error) error->clear();
        const QSet<QString> selectors{"vendorId", "productId", "boardManufacturer", "interfaceNumber", "usagePage", "usage", "transport"};
        for (auto it = profile.match.begin(); it != profile.match.end(); ++it)
            if (!selectors.contains(it.key())) return reject("Unknown ASUS Aura USB match selector: " + it.key());
        // The product ID names the controller, not the board. ASUS, OpenRGB and SignalRGB use the same five.
        static const QSet<int> controllers{0x18f3, 0x1939, 0x19af, 0x1aa6, 0x1bed};
        const auto pid = profile.match.value("productId");
        if (profile.driverId != "asus.aura-usb" || profile.id.trimmed().isEmpty() || profile.name.trimmed().isEmpty() ||
            !numberEquals(profile.match.value("vendorId"), 0x0b05) ||
            !pid.isDouble() || pid.toDouble() != pid.toInt() || !controllers.contains(pid.toInt()) ||
            !numberEquals(profile.match.value("interfaceNumber"), 2) ||
            profile.match.value("boardManufacturer").toString().trimmed().compare("ASUSTeK COMPUTER INC.", Qt::CaseInsensitive) != 0 ||
            (profile.match.contains("transport") && profile.match.value("transport") != QJsonValue("hid")))
            return reject("ASUS Aura USB requires a documented HID 0B05 controller, interface 2 and the ASUS baseboard manufacturer");
        // OpenRGB opens 19AF only through this collection.
        const bool usage = pid.toInt() == 0x19af;
        if (usage ? !numberEquals(profile.match.value("usagePage"), 0xff72) || !numberEquals(profile.match.value("usage"), 0xa1)
                  : profile.match.contains("usagePage") || profile.match.contains("usage"))
            return reject("ASUS Aura USB requires usage FF72/A1 for 19AF and none for the other controllers");
        if (profile.channels.isEmpty() || profile.channels.size() > MaxHeaders) return reject("ASUS Aura USB requires 1 to 3 ARGB headers");
        QSet<QString> ids;
        QSet<int> headers;
        for (const auto& channel : profile.channels) {
            const auto address = channel.address.value("header");
            const int header = address.isDouble() && address.toDouble() == address.toInt() ? address.toInt() : -1;
            if (channel.address.size() != 1 || header < 0 || header >= MaxHeaders || headers.contains(header) ||
                channel.id.trimmed().isEmpty() || ids.contains(channel.id) || channel.maxLeds < 1 ||
                channel.maxLeds > MaxLeds || channel.fixedLeds != 0 || !channel.direct ||
                !channel.nativeModes.isEmpty() || (!channel.kind.isEmpty() && channel.kind != "argb-5v"))
                return reject("Invalid or duplicate ASUS Aura USB ARGB channel");
            headers.insert(header); ids.insert(channel.id);
        }
        return true;
    }

    std::unique_ptr<IDriver> create(IHidDevice& transport, const DeviceProfile& profile) override
    {
        if (!acceptsProfile(profile, nullptr)) return {};
        return std::make_unique<AsusAuraUsbDriver>(transport, profile);
    }
};
#include "AsusAuraUsbModule.moc"

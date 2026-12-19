// SPDX-License-Identifier: GPL-2.0-or-later
// ASRock motherboards with the Polychrome USB controller: live colors on headers and onboard zones.
// Never run on real hardware by us; sources, limits and left-out commands: docs/ASROCK_POLYCHROME_USB_PROTOCOL.md.
#include "modules/IDriverModule.h"
#include "protocol/AsrockPolychromeProtocol.h"
#include <QObject>
#include <QSet>
#include <algorithm>
#include <chrono>
#include <optional>
#include <stdexcept>

namespace {
using namespace AsrockPolychrome;

bool numberEquals(const QJsonValue& value, int expected)
{
    return value.isDouble() && value.toDouble() == expected;
}

class AsrockPolychromeDriver final : public IDriver {
public:
    AsrockPolychromeDriver(IHidDevice& transport, const DeviceProfile& profile) : transport_(transport)
    {
        for (const auto& channel : profile.channels) channels_.insert(channel.id, channel);
    }

    bool setNativeMode(const QString&, const NativeEffect&) override { return false; }
    bool framePending() const override { return pending_; }

    bool pushColors(const QString& id, const QVector<RgbColor>& colors) override
    {
        pending_ = false;
        if (!transport_.isOpen()) return false;
        const auto channel = channels_.constFind(id);
        if (channel == channels_.cend() || colors.isEmpty() || colors.size() > channel->maxLeds) return false;
        if (!zones_ && !readZones()) return false;
        const int zone = channel->address.value("zone").toInt();
        const auto name = (channel->label.isEmpty() ? id : channel->label).toStdString();
        if (!zones_->has(zone)) throw std::runtime_error("This ASRock board has no zone \"" + name + "\"");
        const int leds = zones_->leds[std::size_t(zone)];
        if (colors.size() > leds)
            throw std::runtime_error("\"" + name + "\" is set to " + std::to_string(leds) + " LEDs on this ASRock board");
        std::vector<Color> strip;
        strip.reserve(std::size_t(colors.size()));
        for (const auto& color : colors) strip.push_back({color.r, color.g, color.b});
        if (colors_[std::size_t(zone)] != strip) { colors_[std::size_t(zone)] = std::move(strip); changed_ = true; }

        // Every frame carries all zones, so channels pushed within one interval share the next one. Unchanged
        // colors are repeated once a second only.
        const auto now = Clock::now();
        if (!changed_ && now < sent_ + std::chrono::seconds(1)) return true;
        // ASRock's software waits 50 ms after each frame. The session keeps the newest colors until then.
        if (now < sent_ + std::chrono::milliseconds(50)) { pending_ = true; return true; }
        for (const auto& report : FrameReports(*zones_, colors_))
            if (!transport_.writeOutputReport(report.data(), report.size())) return false;
        sent_ = Clock::now(); changed_ = false;
        return true;
    }

private:
    using Clock = std::chrono::steady_clock;
    using Table = std::array<std::uint8_t, ZoneCount>;
    std::optional<Table> ask(const Report& request)
    {
        std::array<std::uint8_t, 64> reply{}; // Without the report ID, so the table starts at 4
        if (!transport_.writeOutputReport(request.data(), request.size()) ||
            transport_.readInputReport(reply.data(), reply.size()) < 12) return {};
        Table table;
        std::copy_n(reply.begin() + 4, table.size(), table.begin());
        return table;
    }
    // Asked only once, before the first frame: replies to frames stay unread (as in ASRock's software) and a later
    // question could receive one of them.
    bool readZones()
    {
        const auto leds = ask(LedCountRequest());
        if (!leds || std::any_of(leds->begin(), leds->end(), [](int count) { return count > MaxZoneLeds; })) return false;
        const auto active = ask(ActiveZonesRequest());
        if (!active || (*active)[0] == 0) return false;
        zones_ = Zones{*leds, (*active)[0]};
        return true;
    }

    IHidDevice& transport_;
    QMap<QString, ChannelProfile> channels_;
    std::optional<Zones> zones_;
    ZoneColors colors_;
    Clock::time_point sent_{};
    bool changed_ = false, pending_ = false;
};
}

class AsrockPolychromeModule final : public QObject, public IDriverModule {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID DRIVER_MODULE_IID FILE "module.json")
    Q_INTERFACES(IDriverModule)
public:
    bool acceptsProfile(const DeviceProfile& profile, QString* error) const override
    {
        const auto reject = [error](const QString& reason) { if (error) *error = reason; return false; };
        if (error) error->clear();
        if (profile.driverId != "asrock.polychrome-usb" || profile.match.size() != 2 ||
            !numberEquals(profile.match.value("vendorId"), 0x26ce) ||
            !numberEquals(profile.match.value("productId"), 0x01a2))
            return reject("ASRock Polychrome requires exactly HID 26CE:01A2");
        if (profile.channels.isEmpty()) return reject("ASRock Polychrome requires at least one zone");
        QSet<QString> ids;
        QSet<int> zones;
        for (const auto& channel : profile.channels) {
            const auto address = channel.address.value("zone");
            const int zone = address.isDouble() && address.toDouble() == address.toInt() ? address.toInt() : -1;
            if (channel.address.size() != 1 || zone < 0 || zone >= ZoneCount || zones.contains(zone) ||
                channel.id.trimmed().isEmpty() || ids.contains(channel.id) || channel.maxLeds < 1 ||
                channel.maxLeds > MaxZoneLeds || !channel.direct || !channel.nativeModes.isEmpty() ||
                (zone < 2 && channel.maxLeds != 1)) // A 12 V header has one color.
                return reject("Invalid or duplicate ASRock Polychrome zone");
            zones.insert(zone); ids.insert(channel.id);
        }
        return true;
    }

    std::unique_ptr<IDriver> create(IHidDevice& transport, const DeviceProfile& profile) override
    {
        if (!acceptsProfile(profile, nullptr)) return {};
        return std::make_unique<AsrockPolychromeDriver>(transport, profile);
    }
};
#include "AsrockPolychromeModule.moc"

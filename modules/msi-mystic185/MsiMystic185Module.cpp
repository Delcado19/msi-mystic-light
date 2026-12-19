// SPDX-License-Identifier: GPL-2.0-or-later
// MSI Mystic Light boards with the 185-byte settings report: live colors on ARGB headers 1 and 2 only.
// Derived from OpenRGB (see protocol/MsiMystic185Protocol.h). Never run on real hardware by us; sources,
// limits and left-out commands: docs/MSI_MYSTIC_185_PROTOCOL.md.
#include "modules/IDriverModule.h"
#include "protocol/MsiMystic185Protocol.h"
#include <QObject>
#include <QSet>
#include <algorithm>
#include <chrono>
#include <optional>
#include <thread>

namespace {
using namespace MsiMystic185;

bool numberEquals(const QJsonValue& value, int expected)
{
    return value.isDouble() && value.toDouble() == expected;
}

class MsiMystic185Driver final : public IDriver {
public:
    MsiMystic185Driver(IHidDevice& transport, const DeviceProfile& profile) : transport_(transport)
    {
        for (const auto& channel : profile.channels) channels_.insert(channel.id, channel);
    }

    bool setNativeMode(const QString&, const NativeEffect&) override { return false; }
    bool framePending() const override { return pending_; }

    bool pushColors(const QString& id, const QVector<RgbColor>& colors) override
    {
        pending_ = false;
        if (!transport_.isOpen()) return invalidate();
        const auto channel = channels_.constFind(id);
        if (channel == channels_.cend() || colors.isEmpty() || colors.size() > channel->maxLeds) return false;
        // The controller needs 100 ms after a settings report. The session keeps the newest frame until then.
        if (Clock::now() < readyAfter_) { pending_ = true; return true; }
        const int header = channel->address.value("header").toInt();
        if (!enabled_.contains(header)) {
            if (!settings_ && !readSettings()) return invalidate();
            auto next = *settings_;
            EnableStrip(next, header);
            if (!transport_.sendFeatureReport(next.data(), next.size())) return invalidate();
            settings_ = next; enabled_.insert(header);
            readyAfter_ = Clock::now() + std::chrono::milliseconds(100);
            pending_ = true;
            return true;
        }
        std::vector<Color> strip;
        strip.reserve(std::size_t(colors.size()));
        for (const auto& color : colors) strip.push_back({color.r, color.g, color.b});
        const auto report = StripReport(header, strip);
        // MSI and OpenRGB leave 13 ms between color reports. Waiting here, not via framePending(), keeps a
        // constantly changing first header from starving the second one.
        std::this_thread::sleep_until(nextStrip_);
        if (!transport_.sendFeatureReport(report.data(), report.size())) return invalidate();
        nextStrip_ = Clock::now() + std::chrono::milliseconds(13);
        return true;
    }

private:
    using Clock = std::chrono::steady_clock;
    // Read-only check that this really is the 185-byte family (162- and 112-byte controllers answer shorter),
    // the way OpenRGB and MSI tell them apart. Nothing is written before it succeeds.
    bool readSettings()
    {
        std::array<std::uint8_t, 200> buffer{};
        buffer[0] = 0x52;
        const auto length = transport_.getFeatureReport(buffer.data(), buffer.size());
        if ((length != 185 && length != 186) || buffer[0] != 0x52) return false;
        Settings read;
        std::copy_n(buffer.begin(), read.size(), read.begin());
        settings_ = SessionSettings(read);
        return true;
    }
    bool invalidate()
    {
        settings_.reset(); enabled_.clear(); readyAfter_ = {}; pending_ = false;
        return false;
    }

    IHidDevice& transport_;
    QMap<QString, ChannelProfile> channels_;
    std::optional<Settings> settings_;
    QSet<int> enabled_;
    Clock::time_point readyAfter_{}, nextStrip_{};
    bool pending_ = false;
};
}

class MsiMystic185Module final : public QObject, public IDriverModule {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID DRIVER_MODULE_IID FILE "module.json")
    Q_INTERFACES(IDriverModule)
public:
    bool acceptsProfile(const DeviceProfile& profile, QString* error) const override
    {
        const auto reject = [error](const QString& reason) { if (error) *error = reason; return false; };
        if (error) error->clear();
        const QSet<QString> selectors{"vendorId", "productId", "boardManufacturer", "usagePage", "usage", "transport"};
        for (auto it = profile.match.begin(); it != profile.match.end(); ++it)
            if (!selectors.contains(it.key())) return reject("Unknown MSI Mystic 185 match selector: " + it.key());
        if (profile.driverId != "msi.mystic185" || profile.id.trimmed().isEmpty() || profile.name.trimmed().isEmpty() ||
            !numberEquals(profile.match.value("vendorId"), 0x1462) ||
            !numberEquals(profile.match.value("usagePage"), 1) || !numberEquals(profile.match.value("usage"), 0) ||
            profile.match.value("boardManufacturer").toString().trimmed().compare("Micro-Star International Co., Ltd.", Qt::CaseInsensitive) != 0 ||
            (profile.match.contains("transport") && profile.match.value("transport") != QJsonValue("hid")))
            return reject("MSI Mystic 185 requires HID 1462, usage 1/0 and the MSI baseboard manufacturer");
        // The product ID is the board's MS number, so it names the board (MSI's own software selects by it too).
        // Only IDs whose ARGB header count agrees in OpenRGB, SignalRGB and MSI's catalog.
        static const QSet<int> oneHeader{
            0x7c82, 0x7c92, 0x7c98, 0x7d14, 0x7d18, 0x7d19, 0x7d20, 0x7d29, 0x7d33, 0x7d36,
            0x7d40, 0x7d73, 0x7e03};
        static const QSet<int> twoHeaders{
            0x7c71, 0x7c73, 0x7c75, 0x7c77, 0x7c79, 0x7c80, 0x7c81, 0x7c90, 0x7c91, 0x7c94,
            0x7c95, 0x7d03, 0x7d06, 0x7d07, 0x7d08, 0x7d09, 0x7d13, 0x7d15, 0x7d17, 0x7d25,
            0x7d27, 0x7d28, 0x7d30, 0x7d31, 0x7d32, 0x7d37, 0x7d38, 0x7d41, 0x7d42, 0x7d43,
            0x7d46, 0x7d50, 0x7d51, 0x7d52, 0x7d53, 0x7d54, 0x7d59, 0x7d67, 0x7d69, 0x7d74,
            0x7d75, 0x7d76, 0x7d77, 0x7d78, 0x7d90, 0x7d91, 0x7d93, 0x7d96, 0x7d97, 0x7d98,
            0x7d99, 0x7e01, 0x7e06, 0x7e07, 0x7e09, 0x7e10};
        const auto pid = profile.match.value("productId");
        const int headerCount = !pid.isDouble() || pid.toDouble() != pid.toInt() ? 0
            : oneHeader.contains(pid.toInt()) ? 1 : twoHeaders.contains(pid.toInt()) ? 2 : 0;
        if (!headerCount || profile.channels.isEmpty() || profile.channels.size() > headerCount)
            return reject("MSI Mystic 185 requires a documented product ID and no more than its ARGB headers");
        QSet<QString> ids;
        QSet<int> headers;
        for (const auto& channel : profile.channels) {
            const auto address = channel.address.value("header");
            const int header = numberEquals(address, 0) ? 0 : numberEquals(address, 1) ? 1 : -1;
            if (channel.address.size() != 1 || header < 0 || header >= headerCount || headers.contains(header) ||
                channel.id.trimmed().isEmpty() || ids.contains(channel.id) || channel.maxLeds < 1 ||
                channel.maxLeds > MaxLeds || channel.fixedLeds != 0 || !channel.direct ||
                !channel.nativeModes.isEmpty() || (!channel.kind.isEmpty() && channel.kind != "argb-5v"))
                return reject("Invalid or duplicate MSI Mystic 185 ARGB channel");
            headers.insert(header); ids.insert(channel.id);
        }
        return true;
    }

    std::unique_ptr<IDriver> create(IHidDevice& transport, const DeviceProfile& profile) override
    {
        if (!acceptsProfile(profile, nullptr)) return {};
        return std::make_unique<MsiMystic185Driver>(transport, profile);
    }
};
#include "MsiMystic185Module.moc"

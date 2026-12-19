// SPDX-License-Identifier: GPL-2.0-or-later
// Gigabyte Fusion2 USB direct-only module. Protocol logic derived from
// OpenRGB, c1274327 (jackun, megadjc); see protocol/GigabyteFusion2Protocol.h.
// Most board profiles are generated from OpenRGB's GPL-2.0-only device table, see THIRD_PARTY_NOTICES.md.
// Approved scope, data provenance and hardware limitations: docs/GIGABYTE_FUSION2_USB.md.
#include "modules/IDriverModule.h"
#include "protocol/GigabyteFusion2Protocol.h"
#include <QObject>
#include <QSet>
#include <chrono>
#include <optional>
#include <stdexcept>

namespace {
using namespace GigabyteFusion2;

bool textEquals(const QJsonValue& value, const QString& expected)
{
    return value.isString() && value.toString().trimmed().compare(expected, Qt::CaseInsensitive) == 0;
}
bool numberEquals(const QJsonValue& value, int expected)
{
    return value.isDouble() && value.toDouble() == expected;
}

class GigabyteFusion2Driver final : public IDriver {
public:
    GigabyteFusion2Driver(IHidDevice& transport, const DeviceProfile& profile)
        : transport_(transport), productId_(profile.match.value("productId").toInt())
    {
        for (const auto& channel : profile.channels) channels_.insert(channel.id, {channel, {}, {}});
    }

    bool setNativeMode(const QString&, const NativeEffect&) override { return false; }
    bool framePending() const override { return pending_; }

    bool pushColors(const QString& id, const QVector<RgbColor>& colors) override
    {
        pending_ = false;
        if (!transport_.isOpen()) return invalidate();
        auto channel = channels_.find(id);
        if (channel == channels_.end() || colors.isEmpty() || colors.size() > channel->profile.maxLeds) return false;
        const int header = channel->profile.address.value("command").toInt() - 0x58;
        try {
            if (!channel->calibration) {
                Report info{};
                if (!readCalibration(false, info) || info[2] != 0) return invalidate();
                const auto calibration = HeaderCalibration(info, header);
                // IT5711's CC61 is required by the approved initialization contract, even though
                // these two external headers use CC60. Unused extended slots may be OFF (zero).
                if (productId_ == 0x5711 && !readCalibration(true, info)) return invalidate();
                channel->calibration = calibration;
            }
            // Session intent is monotonic. A failed transfer invalidates applied state, but must
            // not let a retry clear another explicitly driven header's already requested bit.
            sessionMask_ |= 1 << header;
            if (appliedMask_ != sessionMask_) {
                if (!send(DirectModeReport(std::uint8_t(sessionMask_)))) return false;
                appliedMask_ = sessionMask_;
                readyAfter_ = Clock::now() + std::chrono::milliseconds(50);
                pending_ = true;
                return true;
            }
            // OpenRGB waits 50 ms after CC32. Retain the newest host frame instead of sleeping;
            // the deadline is device-wide because activating a peer also changes the shared mask.
            if (Clock::now() < readyAfter_) { pending_ = true; return true; }
            std::vector<Color> next;
            next.reserve(std::size_t(colors.size()));
            for (const auto& color : colors) next.push_back({color.r, color.g, color.b});
            if (next == channel->colors) return true;
            const auto reports = StripReports(std::uint8_t(0x58 + header), next, *channel->calibration);
            for (const auto& report : reports) if (!send(report)) return false;
            channel->colors = std::move(next);
            return true;
        } catch (const std::invalid_argument&) {
            return invalidate();
        }
    }

private:
    using Clock = std::chrono::steady_clock;
    struct ChannelState {
        ChannelProfile profile;
        std::optional<std::uint32_t> calibration;
        std::vector<Color> colors;
    };
    bool invalidate()
    {
        for (auto& channel : channels_) { channel.calibration.reset(); channel.colors.clear(); }
        appliedMask_ = -1; readyAfter_ = {}; pending_ = false;
        return false;
    }
    bool send(const Report& report)
    {
        return transport_.sendFeatureReport(report.data(), report.size()) || invalidate();
    }
    bool readCalibration(bool extra, Report& response)
    {
        if (!send(CalibrationRequest(extra))) return false;
        response = {}; response[0] = 0xcc;
        return transport_.getFeatureReport(response.data(), response.size()) == response.size() && response[0] == 0xcc;
    }

    IHidDevice& transport_;
    int productId_;
    QMap<QString, ChannelState> channels_;
    int sessionMask_ = 0, appliedMask_ = -1;
    Clock::time_point readyAfter_{};
    bool pending_ = false;
};
}

class GigabyteFusion2Module final : public QObject, public IDriverModule {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID DRIVER_MODULE_IID FILE "module.json")
    Q_INTERFACES(IDriverModule)
public:
    bool acceptsProfile(const DeviceProfile& profile, QString* error) const override
    {
        const auto reject = [error](const QString& reason) { if (error) *error = reason; return false; };
        if (error) error->clear();
        const QSet<QString> selectors{"vendorId", "productId", "boardManufacturer", "boardModel", "usagePage", "usage", "transport"};
        for (auto it = profile.match.begin(); it != profile.match.end(); ++it)
            if (!selectors.contains(it.key())) return reject("Unknown or unqualified Gigabyte match selector: " + it.key());
        if (profile.driverId != "gigabyte.fusion2-usb" || profile.id.trimmed().isEmpty() || profile.name.trimmed().isEmpty() ||
            !numberEquals(profile.match.value("vendorId"), 0x048d) ||
            !numberEquals(profile.match.value("usagePage"), 0xff89) || !numberEquals(profile.match.value("usage"), 0xcc) ||
            !textEquals(profile.match.value("boardManufacturer"), "Gigabyte Technology Co., Ltd.") ||
            (profile.match.contains("transport") && profile.match.value("transport") != QJsonValue("hid")))
            return reject("Gigabyte Fusion2 requires HID 048D, FF89/CC and the explicit baseboard manufacturer");

        // Never a generic PID fallback: each profile names one exact board. The shipped profiles are the board list;
        // how a board qualifies (two sources, one controller, same ARGB headers) is in the document above.
        const auto productId = profile.match.value("productId");
        const int pid = productId.isDouble() && productId.toDouble() == productId.toInt() ? productId.toInt() : 0;
        if (!QSet<int>{0x8297, 0x5702, 0x5711, 0x8950}.contains(pid) || !profile.match.value("boardModel").isString() ||
            profile.match.value("boardModel").toString().trimmed().isEmpty() || profile.channels.isEmpty() || profile.channels.size() > 2)
            return reject("Gigabyte Fusion2 requires an exact board model, a documented controller and 1 to 2 ARGB headers");
        QSet<QString> ids;
        QSet<int> headers;
        for (const auto& channel : profile.channels) {
            if (channel.address.size() != 2 || !channel.address.contains("zone") || !channel.address.contains("command"))
                return reject("Gigabyte ARGB addresses require only zone and command");
            const auto command = channel.address.value("command");
            const int header = numberEquals(command, 0x58) ? 0 : numberEquals(command, 0x59) ? 1 : -1;
            if (header < 0 || !numberEquals(channel.address.value("zone"), (pid == 0x8950 ? 2 : 5) + header) ||
                headers.contains(header) || channel.id.trimmed().isEmpty() || ids.contains(channel.id) ||
                channel.maxLeds < 1 || channel.maxLeds > GigabyteFusion2::MaxLeds || channel.fixedLeds != 0 ||
                !channel.direct || !channel.nativeModes.isEmpty() || (!channel.kind.isEmpty() && channel.kind != "argb-5v"))
                return reject("Invalid or duplicate Gigabyte ARGB channel, command, capacity or capabilities");
            headers.insert(header); ids.insert(channel.id);
        }
        return true;
    }

    std::unique_ptr<IDriver> create(IHidDevice& transport, const DeviceProfile& profile) override
    {
        if (!acceptsProfile(profile, nullptr)) return {};
        return std::make_unique<GigabyteFusion2Driver>(transport, profile);
    }
};
#include "GigabyteFusion2Module.moc"

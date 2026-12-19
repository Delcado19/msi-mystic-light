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
int headerIndex(const QJsonValue& command)
{
    for (std::size_t header = 0; header < HeaderCommands.size(); ++header)
        if (numberEquals(command, HeaderCommands[header])) return int(header);
    return -1;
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
        const int header = headerIndex(channel->profile.address.value("command"));
        try {
            if (!channel->calibration) {
                Report info{};
                if (!readCalibration(false, info)) return invalidate();
                // Some boards have two controllers with the same IDs; only number 0 has the ARGB headers (OpenRGB's
                // layouts and Gigabyte's own software). The other one drives onboard LEDs with the same commands.
                if (info[2] != 0) {
                    invalidate();
                    throw std::runtime_error("This is the board's second lighting controller, without ARGB headers. "
                        "Assign the headers to the other entry of this board");
                }
                // IT5711's CC61 is required by the approved initialization contract, also for headers 1 and 2,
                // whose calibration is in CC60. Slots of headers not driven here may be OFF (zero).
                Report extra{};
                if (productId_ == 0x5711 && !readCalibration(true, extra)) return invalidate();
                channel->calibration = HeaderCalibration(header < 2 ? info : extra, header);
            }
            // Session intent is monotonic. A failed transfer invalidates applied state, but must
            // not let a retry clear another explicitly driven header's already requested bit.
            sessionMask_ |= HeaderBits[std::size_t(header)];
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
            const auto reports = StripReports(HeaderCommands[std::size_t(header)], next, *channel->calibration);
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
        // how a board qualifies (two sources, same ARGB headers) is in the document above.
        const auto productId = profile.match.value("productId");
        const int pid = productId.isDouble() && productId.toDouble() == productId.toInt() ? productId.toInt() : 0;
        if (!QSet<int>{0x8297, 0x5702, 0x5711, 0x8950}.contains(pid) || !profile.match.value("boardModel").isString() ||
            profile.match.value("boardModel").toString().trimmed().isEmpty() || profile.channels.isEmpty())
            return reject("Gigabyte Fusion2 requires an exact board model, a documented controller and an ARGB header");
        QSet<QString> ids;
        QSet<int> headers;
        for (const auto& channel : profile.channels) {
            if (channel.address.size() != 2 || !channel.address.contains("zone") || !channel.address.contains("command"))
                return reject("Gigabyte ARGB addresses require only zone and command");
            const int header = headerIndex(channel.address.value("command"));
            // Headers 3 and 4 exist on IT5711 only.
            if (header < 0 || (header > 1 && pid != 0x5711) || !numberEquals(channel.address.value("zone"), (pid == 0x8950 ? 2 : 5) + header) ||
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

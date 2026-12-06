// Restore the original Lighting Studio peripheral encoders behind the shared output review gate.
#include "modules/IDriverModule.h"
#include "protocol/RoccatKoneProtocol.h"
#include "protocol/RazerBasiliskProtocol.h"
#include "protocol/SteelSeriesApex3Protocol.h"
#include "protocol/RoccatVulcanProtocol.h"
#include "protocol/AjazzAk35iV4Protocol.h"
#include <QObject>
#include <QJsonArray>
#include <algorithm>
#include <chrono>
#include <stdexcept>
#include <string>
#include <thread>

namespace {
class PeripheralDriver final : public IDriver {
public:
    PeripheralDriver(IHidDevice& transport, ChannelProfile channel) : transport_(transport), channel_(std::move(channel)) {}
    bool setNativeMode(const QString&,const NativeEffect&) override { return false; }
    bool pushColors(const QString& channel,const QVector<RgbColor>& colors) override {
        if(!transport_.isOpen() || channel!=channel_.id || colors.size()!=channel_.fixedLeds) return false;
        std::vector<MsiColor> rgb; for(const auto color:colors) rgb.push_back({color.r,color.g,color.b});
        const auto protocol=channel_.address.value("protocol").toString();
        if(protocol=="kone") {
            if(!initialized_ && !feature(BuildKoneInitReport())) return false;
            initialized_=true; return feature(BuildKoneColorsReport(rgb));
        }
        if(protocol=="basilisk") {
            // Synapse "brightness off" stores 0 on the device and then sends nothing, so it can keep running
            // (macros, key remaps) without fighting our frames; we restore 255 once a second in case Synapse
            // sets 0 again on start, profile switch or resume (unmeasured). USB capture 2026-11-26.
            // An unchanged frame is only resent with that refresh: every report here shares the mouse's control
            // pipe with Synapse (owner report 2026-11-30, scroll wheel failures; cause not proven). Colors and custom
            // mode stay paired, because the mode report applies the frame (OpenRGB RazerController::SetLEDs).
            const auto now=std::chrono::steady_clock::now(); const auto colorsReport=BuildBasiliskColorsReport(rgb);
            const bool refresh=!initialized_ || now-brightnessSent_>=std::chrono::seconds(1);
            if(!refresh && colorsReport==basiliskSent_) return true;
            if(refresh) {
                if(!feature(BuildBasiliskBrightnessReport(0xFF))) return false;
                initialized_=true; brightnessSent_=now;
            }
            if(!feature(colorsReport) || !feature(BuildBasiliskModeCustomReport())) return false;
            basiliskSent_=colorsReport; return true;
        }
        if(protocol=="apex3") {
            // Brightness is device state; sending it with every frame doubled the writes (audit 2026-11-14).
            if(!initialized_ && !output(BuildApex3BrightnessPacket(100))) return false;
            initialized_=true; return output(BuildApex3ColorsPacket(rgb));
        }
        if(protocol=="ajazz-ak35i-v4") {
            // Captured Direct RGB transaction, docs/AJAZZ_AK35I_V4_PROTOCOL.md section 4: START once per
            // session, then 04 20 + ACK, eight data reports, 04 02 + ACK. Nothing is replayed and no
            // persistent command is sent.
            // Owner hardware test 2026-11-26 (firmware 0109): the keyboard regularly answers an ACK with
            // status 00 or FF for up to ~2 s, then recovers by itself. Failing the frame faulted the output
            // and the reconnect left the keys black for 3 s. A busy answer now only postpones the frame
            // (framePending()); the next attempt starts a fresh transaction. More than maxBusyFrames in a row still fail visibly.
            const auto chunks=BuildAjazzDirectChunks(rgb);
            const auto busy=[this] { if(++busyFrames_<=maxBusyFrames) return true;
                throw std::runtime_error("Keyboard stayed busy for 150 frames; "+ackDetail_); };
            // Firmware V1.09 keeps SET and GET in one buffer and leaves its completion state only on 04 02
            // (static teardown 2026-12-06, docs/AJAZZ_AK35I_V4_PROTOCOL.md "RGBTX state machine resolved").
            // A new SET while the last one still reads 00 can overwrite an unhandled 04 02 and hang the
            // keyboard on FF until its ~2 s timeout, so the next frame first re-reads that answer.
            std::uint8_t resumed=0;
            if(unanswered_) {
                const auto opcode=unanswered_;
                const auto ack=ajazzRead(opcode);
                if(ack==Ack::Failed) throw std::runtime_error(ackDetail_);
                if(unanswered_) return busy(); // still 00: send nothing
                if(ack==Ack::Ok) resumed=opcode; // FF: the keyboard dropped it, start a fresh frame
            }
            if(resumed==0x18) initialized_=true;
            if(!initialized_) {
                const auto start=ajazzCommand(0x18);
                if(start==Ack::Failed) throw std::runtime_error(ackDetail_);
                if(start==Ack::Busy) return busy();
                initialized_=true;
            }
            // A late 01 for 04 20 means the keyboard now waits for the data chunks of a frame.
            auto ack=resumed==0x20 ? Ack::Ok : ajazzCommand(0x20,8);
            if(ack==Ack::Ok) {
                for(const auto& chunk:chunks) if(!feature(chunk)) throw std::runtime_error("Keyboard color data was not sent");
                ack=ajazzCommand(0x02);
            }
            if(ack==Ack::Failed) throw std::runtime_error(ackDetail_);
            if(ack==Ack::Busy) return busy();
            busyFrames_=0; return true;
        }
        if(protocol=="vulcan") {
            // Paired transport routes feature reports to control, output reports to the exact LED endpoint.
            if(!initialized_ && !feature(BuildVulcanEnableDirectReport(true))) return false;
            initialized_=true;
            for(const auto& packet:BuildVulcanColorPackets(rgb)) if(!output(packet)) return false;
            return true;
        }
        return false;
    }
    // A skipped frame stays with the session, see IDriver::framePending().
    bool framePending() const override { return busyFrames_>0; }
private:
    template<class Packet> bool feature(const Packet& packet) { return transport_.sendFeatureReport(packet.data(),packet.size()); }
    template<class Packet> bool output(const Packet& packet) { return transport_.writeOutputReport(packet.data(),packet.size()); }
    // Feature SET, then a 65-byte GET (byte 0 = report ID 0, verified on Windows hidapi 2026-11-26) that
    // must echo the opcode with status 01. A well-formed echo with status 00 (not done yet) is re-read a
    // few times without repeating the SET; FF, or 00 that never clears, means busy. Anything else fails.
    enum class Ack { Ok, Busy, Failed };
    Ack ajazzCommand(std::uint8_t opcode,std::uint8_t arg8=0) {
        const auto name=QString("Keyboard command 04 %1").arg(opcode,2,16,QChar('0'));
        if(!feature(BuildAjazzCommand(opcode,arg8))) { ackDetail_=(name+" was not sent").toStdString(); return Ack::Failed; }
        return ajazzRead(opcode);
    }
    // Reads the answer to the last SET; a 00 that does not clear leaves unanswered_ set (see pushColors).
    Ack ajazzRead(std::uint8_t opcode) {
        const auto name=QString("Keyboard command 04 %1").arg(opcode,2,16,QChar('0'));
        unanswered_=0;
        for(int read=0;read<4;++read) {
            AjazzReport reply{};
            const auto length=transport_.getFeatureReport(reply.data(),reply.size());
            if(AjazzAckOk(reply.data(),length,opcode)) return Ack::Ok;
            // Which step got which answer: the only trace a short dropout leaves (owner report 2026-11-30).
            ackDetail_=(name+QString(": answer of %1 bytes: ").arg(length)+QByteArray(reinterpret_cast<const char*>(reply.data()),int(std::min<std::size_t>(length,8))).toHex(' ')).toStdString();
            const bool echo=length==AJAZZ_V4_REPORT && reply[0]==0 && reply[1]==0x04 && reply[2]==opcode;
            if(!echo || (reply[4]!=0x00 && reply[4]!=0xFF)) return Ack::Failed;
            if(reply[4]==0xFF) return Ack::Busy;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        unanswered_=opcode;
        return Ack::Busy;
    }
    static constexpr int maxBusyFrames=150; // about 5 s at 30 fps; busy phases seen on hardware lasted ~2 s
    IHidDevice& transport_; ChannelProfile channel_; bool initialized_=false; int busyFrames_=0;
    std::uint8_t unanswered_=0; // opcode whose SET still read 00 (not yet handled by the keyboard); 0 = none
    std::chrono::steady_clock::time_point brightnessSent_;
    std::string ackDetail_;
    decltype(BuildBasiliskColorsReport({})) basiliskSent_{};
};
}
class PeripheralModule final : public QObject, public IDriverModule {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID DRIVER_MODULE_IID FILE "module.json")
    Q_INTERFACES(IDriverModule)
public:
    bool acceptsProfile(const DeviceProfile& profile,QString* error) const override {
        const auto reject=[&] { if(error) *error="Invalid peripheral protocol/profile selectors"; return false; };
        if(profile.driverId!="lighting.peripherals" || profile.channels.size()!=1) return reject();
        const auto& channel=profile.channels[0]; const auto protocol=channel.address.value("protocol").toString();
        const int vid=profile.match.value("vendorId").toInt(), pid=profile.match.value("productId").toInt();
        const int iface=profile.match.value("interfaceNumber").toInt(-1), usage=profile.match.value("usagePage").toInt(-1);
        const bool kone=protocol=="kone" && vid==0x1e7d && (pid==0x2e27 || pid==0x2e2c) && iface==0 && usage==11 && channel.id=="RoccatKone";
        const bool basilisk=protocol=="basilisk" && vid==0x1532 && pid==0x0099 && iface==3 && usage==12 && channel.id=="RazerBasiliskV3";
        const bool apex=protocol=="apex3" && vid==0x1038 && pid==0x161a && iface==3 && channel.id=="SteelSeriesApex3";
        const bool vulcan=protocol=="vulcan" && vid==0x1e7d && (pid==0x307a || pid==0x3098) && iface==3 && usage==1 && channel.id=="RoccatVulcan";
        // AK35I V4: only the FF13:0001 control collection; never the FF68 TFT collection or the FEFE receiver.
        const bool ajazz=protocol=="ajazz-ak35i-v4" && vid==0x0c45 && pid==0x8009 && iface==3 && usage==0xff13 &&
            profile.match.value("usage").toInt(-1)==1 && channel.id=="AjazzAk35iV4";
        const int count=ajazz ? AJAZZ_V4_LEDS : vulcan ? 144 : apex ? 10 : 11;
        if(!(kone || basilisk || apex || vulcan || ajazz) || !channel.direct || !channel.nativeModes.isEmpty() || channel.maxLeds!=count || channel.fixedLeds!=count) return reject();
        return true;
    }
    std::unique_ptr<IDriver> create(IHidDevice& transport,const DeviceProfile& profile) override {
        if(!acceptsProfile(profile,nullptr)) return {};
        return std::make_unique<PeripheralDriver>(transport,profile.channels[0]);
    }
};
#include "PeripheralModule.moc"

#include <algorithm>
#include "HardwareOutput.h"
#include "hid/HidApiDevice.h"
#include "backends/AuxiliaryHardware.h"
#include <stdexcept>

namespace {
class RecordingTransport : public IHidDevice {
public:
    explicit RecordingTransport(std::shared_ptr<QVector<QByteArray>> reports) : reports_(std::move(reports)) {}
    bool open(std::uint16_t,std::uint16_t) override { return false; }
    void close() override { open_=false; }
    bool isOpen() const override { return open_; }
    bool writeOutputReport(const std::uint8_t* bytes,std::size_t count) override { return sendFeatureReport(bytes,count); }
    bool sendFeatureReport(const std::uint8_t* bytes,std::size_t count) override {
        if(!open_) return false;
        reports_->append(QByteArray(reinterpret_cast<const char*>(bytes),qsizetype(count))); return true;
    }
    // Dry-run acknowledgement so drivers that read ACKs (AJAZZ AK35I V4) can be serialized for the review
    // gate: echoes the last recorded report with status byte 4 = 0x01. Real devices are never answered this
    // way; the reads themselves are not recorded.
    std::size_t getFeatureReport(std::uint8_t* buffer,std::size_t length) override {
        if(!open_ || !buffer || reports_->isEmpty()) return 0;
        auto reply=reports_->last(); if(reply.size()>4) reply[4]=char(0x01);
        const auto size=std::min<std::size_t>(length,std::size_t(reply.size()));
        std::copy_n(reply.constData(),size,reinterpret_cast<char*>(buffer)); return size;
    }
private:
    bool open_=true;
    std::shared_ptr<QVector<QByteArray>> reports_;
};
bool sameEndpoint(const DeviceIdentity& a,const DeviceIdentity& b)
{
    return a.transport==b.transport && a.path==b.path && a.vendorId==b.vendorId && a.productId==b.productId &&
        a.usagePage==b.usagePage && a.usage==b.usage && a.interfaceNumber==b.interfaceNumber;
}
class PairedTransport final : public IHidDevice {
public:
    HidApiDevice control, leds;
    bool open(std::uint16_t,std::uint16_t) override { return false; }
    void close() override { control.close(); leds.close(); }
    bool isOpen() const override { return control.isOpen() && leds.isOpen(); }
    bool sendFeatureReport(const std::uint8_t* bytes,std::size_t count) override { return isOpen() && control.sendFeatureReport(bytes,count); }
    bool writeOutputReport(const std::uint8_t* bytes,std::size_t count) override { return isOpen() && leds.writeOutputReport(bytes,count); }
};
}
DeviceIdentity vulcanControlIdentity(const DeviceIdentity& led,const std::vector<HidDescriptor>& devices)
{
    DeviceIdentity result; int controls=0, ledEndpoints=0; bool selectedLed=false;
    for(const auto& device:devices) if(device.vendorId==led.vendorId && device.productId==led.productId) {
        if(device.interfaceNumber==3 && device.usagePage==1) { ++ledEndpoints; if(QString::fromUtf8(device.path.c_str())==led.path) selectedLed=true; }
        if(device.interfaceNumber==1 && device.usagePage==11) { result=deviceIdentity(device,{}); ++controls; }
    }
    // Never pair interfaces by enumeration order: multiple identical keyboards need explicit pairing support.
    if(controls!=1 || ledEndpoints!=1 || !selectedLed) throw std::runtime_error("Cannot uniquely pair Vulcan control and LED interfaces");
    return result;
}
namespace {
bool verified(const OutputProof& proof)
{
    const bool hid=proof.identity.transport=="hid";
    const auto devices=hid ? HidApiDevice::enumerate(proof.identity.vendorId,proof.identity.productId) : std::vector<HidDescriptor>{};
    if(!proof.controlIdentity.path.isEmpty()) {
        try { if(!sameEndpoint(vulcanControlIdentity(proof.identity,devices),proof.controlIdentity)) return false; }
        catch(const std::exception&) { return false; }
    }
    auto candidates=findProfileCandidates(devices,readBoardIdentity(),{proof.profile});
    if(!hid) candidates+=scanAuxiliaryHardware({proof.profile});
    for(const auto& candidate:candidates) if(sameEndpoint(candidate.device,proof.identity)) return true;
    return false;
}
// Runs on every HID arrival/removal, once per output: it only reads Windows' device list. A HID interface path
// names vendor, product, interface and collection, so a different device cannot answer under the same path.
bool present(const OutputProof& proof)
{
    const auto paths=OutputScheduler::presentHidPaths();
    if(!paths) return verified(proof);
    return paths->contains(proof.identity.path.toLower()) &&
        (proof.controlIdentity.path.isEmpty() || paths->contains(proof.controlIdentity.path.toLower()));
}
void loadModules(ModuleRegistry& modules,const QString& directory)
{
    const auto errors=modules.loadDirectory(directory);
    if(!errors.isEmpty()) throw std::runtime_error(errors.join("\n").toStdString());
}
}
QVector<QByteArray> previewOutputReports(const ModuleRegistry& modules,const OutputProof& proof)
{
    auto reports=std::make_shared<QVector<QByteArray>>(); OutputSession session;
    if(!session.connect(modules,proof.identity,proof.profile,std::make_unique<RecordingTransport>(reports)) ||
        !session.stage(proof.initial) || !session.flush()) throw std::runtime_error(session.error().toStdString());
    return *reports;
}
QVector<ProfileCandidate> scanProfiles(const QVector<DeviceProfile>& profiles,const QStringList& profileIds,bool probeRam)
{
    QVector<DeviceProfile> wanted; QSet<QPair<int,int>> ids; std::vector<HidDescriptor> devices;
    for(const auto& profile:profiles) if(profileIds.contains(profile.id)) {
        wanted.append(profile);
        const QPair<int,int> id{profile.match.value("vendorId").toInt(),profile.match.value("productId").toInt()};
        if(profile.match.value("transport").toString("hid")!="hid" || ids.contains(id)) continue;
        ids.insert(id);
        const auto found=HidApiDevice::enumerate(quint16(id.first),quint16(id.second));
        devices.insert(devices.end(),found.begin(),found.end());
    }
    auto candidates=findProfileCandidates(devices,readBoardIdentity(),wanted);
    candidates+=scanAuxiliaryHardware(wanted,probeRam); // Touches RAM/GPU only for a profile that uses them.
    return candidates;
}
QVector<OutputConnection> authorizeHardwareOutput(QWidget* parent,const QVector<DeviceProfile>& profiles,
    const QVector<OutputFrame>& frames,const QString& moduleDirectory)
{
    Q_UNUSED(parent);
    QStringList ids;
    for(const auto& frame:frames) ids.append(frame.profileId);
    const auto candidates=scanProfiles(profiles,ids);
    ModuleRegistry modules; loadModules(modules,moduleDirectory);
    QVector<OutputProof> proofs;
    for(const auto& frame:frames) {
        OutputProof proof; proof.initial=frame; proof.profile=assignmentProfile(profiles,frame.profileId);
        bool found=false;
        for(const auto& candidate:candidates) if(candidate.profileId==frame.profileId && candidate.device.path==frame.endpoint) {
            proof.identity=candidate.device; found=true; break;
        }
        if(!found) continue; // Saved offline devices must not prevent live output to present headers.
        if(proof.profile.driverId=="lighting.peripherals" && proof.profile.channels[0].address.value("protocol")=="vulcan")
            proof.controlIdentity=vulcanControlIdentity(proof.identity,HidApiDevice::enumerate(proof.identity.vendorId,proof.identity.productId));
        proof.reports=previewOutputReports(modules,proof); proofs.append(proof);
    }
    QVector<OutputConnection> result;
    for(const auto& proof:proofs) {
        result.append({proof.initial,[proof,moduleDirectory] {
            ModuleRegistry modules; loadModules(modules,moduleDirectory);
            // Recheck serialization and that the endpoint is still there before opening hardware.
            if(previewOutputReports(modules,proof)!=proof.reports) throw std::runtime_error("Driver reports changed during connection preparation");
            // Full identity was checked moments ago by the authorization; Windows' device list answers without opening any device, so a
            // hanging one cannot stall this worker here (CodeRabbit PR #10). RAM and GPU have no such list.
            if(!(proof.identity.transport=="hid" ? present(proof) : verified(proof))) throw std::runtime_error("Configured endpoint disappeared or changed identity");
            std::unique_ptr<IHidDevice> transport;
            if(proof.identity.transport!="hid") transport=openAuxiliaryTransport(proof.identity);
            else if(!proof.controlIdentity.path.isEmpty()) {
                auto pair=std::make_unique<PairedTransport>();
                if(!pair->control.openPath(proof.controlIdentity.path.toUtf8().toStdString()) || !pair->leds.openPath(proof.identity.path.toUtf8().toStdString()))
                    throw std::runtime_error("Opening configured Vulcan interfaces failed");
                transport=std::move(pair);
            } else {
                auto single=std::make_unique<HidApiDevice>();
                if(!single->openPath(proof.identity.path.toUtf8().toStdString())) throw std::runtime_error("Opening configured HID path failed");
                transport=std::move(single);
            }
            auto session=std::make_unique<OutputSession>();
            if(!session->connect(modules,proof.identity,proof.profile,std::move(transport))) throw std::runtime_error(session->error().toStdString());
            return session;
        // RAM and GPU are not hot-plugged: a removed one shows up as a failed write (owner concept 2026-11-30).
        },proof.identity.transport=="hid" ? std::function<bool()>([proof] { return present(proof); }) : std::function<bool()>{}});
    }
    return result;
}

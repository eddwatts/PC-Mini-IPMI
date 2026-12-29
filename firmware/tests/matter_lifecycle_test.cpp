#include <cassert>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <utility>
using String=std::string;
#define CONFIG_ENABLE_CHIPOBLE 1
#define portENTER_CRITICAL(x) ((void)(x))
#define portEXIT_CRITICAL(x) ((void)(x))
constexpr bool ENABLE_MATTER=true;
constexpr int CHIP_NO_ERROR=0,WL_CONNECTED=3;
bool loggedIn=true,headerOk=true,setupActive=false,configOk=true,wifiConfigOk=true,matterStarted=false;
std::atomic<bool> otaBusy{false},relayActive{false},matterCommandPending{false};
uint32_t clockNow=100,restartAt=0,cooldown=0;
int commandMux=0;
bool held=false;
struct CaseButton{bool forwarding(){return held;}} casePowerButton;
enum class ThermalCutoffPhase{Idle,HoldingPower};
ThermalCutoffPhase thermalCutoffPhase=ThermalCutoffPhase::Idle;
uint32_t millis(){return clockNow;}
uint32_t lockoutRemaining(uint32_t){return cooldown;}
unsigned randomCounter=58249324;
uint32_t esp_random(){return randomCounter++;}
unsigned starts=0,webStarts=0,releases=0,stops=0,closeCalls=0;
bool canStart=true,networkReady=true,saveOk=true,nvsAvailable=true;
struct ESPStub{unsigned heap=94656,largest=30708;unsigned getFreeHeap(){return heap;}unsigned getMaxAllocHeap(){return largest;}}ESP;
struct WiFiStub {int connected=WL_CONNECTED;int status(){return connected;}} WiFi;
struct MatterStub{bool waitForNetwork(uint32_t timeout){assert(timeout==0);return networkReady;}} Matter;
struct SerialStub {
    void println(const char *){}
    template<class... Args>void printf(const char *,Args...){}
} Serial;
std::vector<std::string> logs;
void logEvent(const char *text){logs.emplace_back(text);}
void relaysOff(){++releases;}
void stopHdd(){++stops;}
void pollFeedback(uint32_t){}
void printWebHeapDiagnostic(const char *){}
bool authorised(){return loggedIn;}
bool mutationHeaderOk(){return headerOk;}
String jsonText(const char *v){return String("\"")+v+"\"";}
struct Server {
    int code=0;String confirm="YES",body;
    std::vector<std::pair<String,String>> fields;
    int args(){return int(fields.size());}
    String argName(int i){return fields.at(i).first;}
    String arg(const char *name){for(auto &field:fields)if(field.first==name)return field.second;return {};}
    String header(const char *){return confirm;}
    void send(int c,const char *,const String &b){code=c;body=b;}
} server;
void apiError(int code,const char *msg){server.code=code;server.body=msg;}
std::vector<uint8_t> disk;
struct Preferences {
    bool begin(const char *n,bool ro){assert(!strcmp(n,"ipmi-matter")&&!ro);return nvsAvailable;}
    size_t getBytesLength(const char *k){assert(!strcmp(k,"boot"));return disk.size();}
    size_t getBytes(const char *k,void *dst,size_t length){assert(!strcmp(k,"boot")&&length==disk.size());memcpy(dst,disk.data(),length);return length;}
    size_t putBytes(const char *k,const void *src,size_t length){
        assert(!strcmp(k,"boot"));if(!saveOk)return 0;
        auto p=static_cast<const uint8_t*>(src);disk.assign(p,p+length);return length;
    }
    void end(){}
};
#include "../MiniIPMIMatter/MatterLifecycleState.h"
void setupWeb(){if(!webStarted){webStarted=true;++webStarts;}}
void setupMatter(){assert(!webStarted&&networkReady);++starts;matterStarted=canStart;matterStartedAt=millis();}
void closeMatterPairWindow(intptr_t){++closeCalls;}
namespace chip{namespace DeviceLayer{
struct ChipManager{int ScheduleWork(void (*f)(intptr_t),intptr_t v){f(v);return CHIP_NO_ERROR;}} manager;
ChipManager& PlatformMgr(){return manager;}
}}
#include "../MiniIPMIMatter/MatterQrPayload.h"
ipmi::MatterQrId matterQrId{0xfff1,0x8001};
#include "../MiniIPMIMatter/MatterLifecycle.h"
using ipmi::MatterIntent;
void setDisk(ipmi::MatterBootRecord record){
    disk.resize(sizeof(record));memcpy(disk.data(),&record,sizeof(record));
}
MatterIntent savedMode(){
    assert(disk.size()==sizeof(ipmi::MatterBootRecord));ipmi::MatterBootRecord record;
    memcpy(&record,disk.data(),sizeof(record));assert(ipmi::validMatterRecord(record));return static_cast<MatterIntent>(record.intent);
}
void boot(){
    clockNow=100;restartAt=cooldown=0;held=false;otaBusy=relayActive=matterCommandPending=false;
    matterStarted=webStarted=matterStartAttempted=matterFinishPending=matterSettling=false;
    matterSettlingAt=matterSettleLogAt=matterOperationalAt=0;ESP={};
    matterOperational=matterFabricConfirmed=matterFabricProbeDone=matterFabricLost=matterBleReleased=false;
    matterPreview.clear();thermalCutoffPhase=ThermalCutoffPhase::Idle;
    setupActive=false;configOk=wifiConfigOk=loggedIn=headerOk=networkReady=canStart=true;
    WiFi.connected=WL_CONNECTED;server={};logs.clear();starts=webStarts=releases=stops=closeCalls=0;
    loadMatterBoot();
    if(!matterBootPending())setupWeb(); // actual .ino has this same guard
}
String prepare(){
    server.fields.clear();prepareMatterPairing();assert(server.code==200);
    char c[12];assert(ipmi::matterManualCode(matterPreview.credentials,c));assert(server.body.find(c)!=String::npos);
    return c;
}
void requestStart(const String &code,const String &transport="wifi"){
    server.fields={{"pairing_code",code},{"transport",transport}};startMatterPairing();
}
int main(){
    boot();assert(webStarted&&!matterBootPending()&&starts==0);pollMatterLifecycle(clockNow);assert(starts==0);
    loggedIn=false;prepareMatterPairing();assert(!matterPreview.ready);
    loggedIn=true;headerOk=false;prepareMatterPairing();assert(server.code==403);
    headerOk=true;WiFi.connected=0;prepareMatterPairing();assert(server.code==409);
    WiFi.connected=WL_CONNECTED;
    auto c=prepare();requestStart("00000000000");assert(server.code==409&&!restartAt);
    clockNow+=300000;requestStart(c);assert(server.code==409&&!restartAt);
    clockNow=100;c=prepare();requestStart(c,"bogus");assert(server.code==400);
    held=true;requestStart(c);assert(server.code==409);held=false;
    saveOk=false;requestStart(c);assert(server.code==500&&!otaBusy);saveOk=true;
    requestStart(c);assert(server.code==202&&savedMode()==MatterIntent::PairWifi&&restartAt&&otaBusy);
    // One-shot is consumed BEFORE any stack/listener work.
    boot();assert(matterBootIntent==MatterIntent::PairWifi&&savedMode()==MatterIntent::Disabled&&!webStarted);
    networkReady=false;pollMatterLifecycle(clockNow);assert(starts==0&&!webStarted);
    networkReady=true;pollMatterLifecycle(clockNow);assert(starts==1&&matterStarted&&!webStarted);
    matterFabricProbeDone=true;pollMatterLifecycle(clockNow);assert(!matterFinishPending&&!matterOperational&&savedMode()==MatterIntent::Disabled);
    // A physical reset cancels the pairing boot without clearing the user's LAN settings.
    boot();assert(webStarted&&!matterBootPending()&&starts==0);
    c=prepare();requestStart(c,"ble");assert(server.code==202&&savedMode()==MatterIntent::PairBle);
    boot();assert(matterBootIntent==MatterIntent::PairBle&&!webStarted);
    pollMatterLifecycle(clockNow);assert(starts==1);
    clockNow+=299999;pollMatterLifecycle(clockNow);assert(!matterFinishPending);
    ++clockNow;pollMatterLifecycle(clockNow);assert(matterFinishPending&&closeCalls==1&&savedMode()==MatterIntent::Disabled&&!webStarted);
    // Do not interrupt a thermal emergency/case hold even after closing the pairing window.
    thermalCutoffPhase=ThermalCutoffPhase::HoldingPower;pollMatterLifecycle(clockNow);assert(!restartAt);
    thermalCutoffPhase=ThermalCutoffPhase::Idle;pollMatterLifecycle(clockNow);assert(restartAt);
    boot();assert(webStarted&&!matterStarted);
    // Complete pairing: persist enable only after the confirmed event/probe.
    c=prepare();requestStart(c);boot();pollMatterLifecycle(clockNow);
    // Finish near the end of the five-minute window: grace must extend past it.
    clockNow+=299000;
    matterFabricConfirmed=true;pollMatterLifecycle(clockNow);
    assert(!matterFinishPending&&matterSettling&&savedMode()==MatterIntent::Enabled&&!webStarted);
    assert(!matterOperational && !otaBusy);
    pollMatterLifecycle(clockNow);assert(!restartAt);
    clockNow+=59999;pollMatterLifecycle(clockNow);
    assert(matterSettleRemainingMs(clockNow)==1 && !restartAt && !webStarted && !otaBusy);
    ++clockNow;
    ESP.heap=10000;pollMatterLifecycle(clockNow);assert(!restartAt&&matterSettling&&!webStarted);
    ESP.heap=94656;ESP.largest=1000;pollMatterLifecycle(clockNow);assert(matterSettling&&!webStarted);
    ESP.largest=30708;WiFi.connected=0;pollMatterLifecycle(clockNow);assert(matterSettling&&!webStarted);
    WiFi.connected=WL_CONNECTED;
    // No reboot: not even a physical hold is terminated by starting HTTP.
    held=true;pollMatterLifecycle(clockNow);
    assert(webStarted&&!matterSettling&&!matterInPairingBoot()&&matterOperational);
    assert(!restartAt&&!otaBusy&&!releases&&!stops&&starts==1&&webStarts==1);
    assert(matterOperationalAt==clockNow&&held&&savedMode()==MatterIntent::Enabled);
    clockNow+=100000;pollMatterLifecycle(clockNow);assert(starts==1&&webStarts==1&&!restartAt);
    // User-initiated later reboot restores the persisted fabric normally.
    boot();assert(matterBootIntent==MatterIntent::Enabled&&!webStarted);
    pollMatterLifecycle(clockNow);assert(starts==1);
    matterFabricProbeDone=true;matterFabricConfirmed=true;pollMatterLifecycle(clockNow);
    assert(!webStarted);matterBleReleased=true;pollMatterLifecycle(clockNow);
    assert(webStarted&&matterOperational&&savedMode()==MatterIntent::Enabled);
    // Disabling retains fabrics, clears only application preference.
    disableMatterWeb();assert(server.code==202&&savedMode()==MatterIntent::Disabled&&restartAt);
    boot();assert(webStarted&&!matterStarted);
    // If old fabric is restored on a pairing boot, the normal confirmed probe follows the same path.
    c=prepare();requestStart(c);boot();pollMatterLifecycle(clockNow);
    matterFabricProbeDone=true;matterFabricConfirmed=true;pollMatterLifecycle(clockNow);
    assert(savedMode()==MatterIntent::Enabled&&!matterFinishPending&&matterSettling);
    // If Alexa removes the only fabric within discovery grace, do not retain
    // the enabled preference or wait out the grace.
    matterFabricLost=true;matterFabricConfirmed=false;
    pollMatterLifecycle(clockNow);
    assert(savedMode()==MatterIntent::Disabled&&matterFinishPending&&!matterSettling&&closeCalls==1);
    pollMatterLifecycle(clockNow);assert(restartAt);
    boot();c=prepare();requestStart(c,"ble");boot();pollMatterLifecycle(clockNow);
    matterFabricConfirmed=true;matterBleReleased=true;pollMatterLifecycle(clockNow);
    clockNow+=60000;pollMatterLifecycle(clockNow);
    assert(matterOperational&&webStarted&&!restartAt&&!matterInPairingBoot());
    assert(starts==1&&releases==0&&stops==0);
    // If stored enabled but no fabric, do not keep an unpaired stack running.
    setDisk(ipmi::matterRecord(MatterIntent::Enabled));
    boot();pollMatterLifecycle(clockNow);matterFabricProbeDone=true;
    pollMatterLifecycle(clockNow);assert(matterFinishPending&&savedMode()==MatterIntent::Disabled);
    // Failed one-shot consumption must not launch Matter.
    setDisk(ipmi::matterRecord(MatterIntent::PairWifi,{20202021,0xf00}));
    saveOk=false;boot();assert(webStarted&&!matterBootPending()&&!starts);saveOk=true;
    // Serial cancel works when HTTP is absent.
    boot();assert(matterInPairingBoot()&&!webStarted);requestMatterOffSerial();assert(restartAt&&savedMode()==MatterIntent::Disabled);
    puts("PASS: actual lifecycle/web handlers: auth, fresh code, transport, NVS guard, one-shot reset, 5-minute timeout, safe restart, confirmed pairing, 60s discovery grace, in-place HTTP, low heap deferral, fabric loss, disable and recovery");
}

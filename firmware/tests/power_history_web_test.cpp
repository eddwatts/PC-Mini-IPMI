#include <cassert>
#include <string>
#include <map>
#include <vector>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include "nvs_flash.h"
#include "../MiniIPMIMatter/Telemetry.h"
struct String:std::string{
    using std::string::string;using std::string::operator=;
    String(std::string s):std::string(s){}
    String(unsigned v):std::string(std::to_string(v)){}
};
static uint64_t fakeUs=0;
int64_t esp_timer_get_time(){return static_cast<int64_t>(fakeUs);}
void logEvent(const char*){}
bool loggedIn=true;
bool authorised(){return loggedIn;}
bool mutationOK=true,otaBusy=false,relayActive=false,matterCommandPending=false;
uint32_t restartAt=0;
enum class ThermalCutoffPhase{Idle,Holding};ThermalCutoffPhase thermalCutoffPhase=ThermalCutoffPhase::Idle;
struct CaseButton{bool held=false;bool forwarding(){return held;}}casePowerButton;
bool mutationHeaderOk(){return mutationOK;}

String jsonText(const char *s){return String("\"")+s+"\"";}
constexpr int CONTENT_LENGTH_UNKNOWN=-1;
struct Server {
    String body;int code=0;String confirm="YES";int arguments=0;
    String header(const char*){return confirm;}
    int args(){return arguments;}
    std::map<std::string,std::string> headers;
    void sendHeader(const char *name,const char *value){headers[name]=value;}
    void setContentLength(int len){assert(len==CONTENT_LENGTH_UNKNOWN);}
    void send(int n,const char *,String text){code=n;body=text;}
    void sendContent(const String &text){body+=text;}
    void sendContent(const char *text){body+=text;}
    void sendContent(const char *text,size_t n){assert(n<=1024);body.append(text,n);}
}server;
void apiError(int code,const char* text){server.code=code;server.body=text;}
std::map<std::string,std::vector<uint8_t>> nvs;
bool historyDedicated=false,historyPartitionReady=true;
size_t fakeFreeEntries=300;
bool failWrites=false;
esp_err_t nvs_get_stats(const char *,nvs_stats_t *stats){stats->free_entries=fakeFreeEntries+126;stats->available_entries=fakeFreeEntries;stats->total_entries=630;return ESP_OK;}

struct Preferences {
    std::string space;
    bool begin(const char *ns,bool,const char *partition=nullptr){space=partition?std::string(partition)+"/"+ns:ns;return true;}
    bool isKey(const char *key){return nvs.count(space+"/"+key)>0;}
    bool remove(const char *key){return nvs.erase(space+"/"+key)>0;}
    size_t getBytesLength(const char *key){const auto k=space+"/"+key;return nvs.count(k)?nvs[k].size():0;}
    size_t getBytes(const char *key,void *buffer,size_t len){const auto k=space+"/"+key;
        if(!nvs.count(k)||nvs[k].size()!=len)return 0;
        memcpy(buffer,nvs[k].data(),len);return len;}
    size_t putBytes(const char *key,const void *buffer,size_t len){const auto *p=static_cast<const uint8_t*>(buffer);
        if(failWrites)return 0;
        nvs[space+"/"+key].assign(p,p+len);return len;}
    bool clear(){
        if(failWrites)return false;
        for(auto it=nvs.begin();it!=nvs.end();){
            if(it->first.rfind(space+"/",0)==0)it=nvs.erase(it);else ++it;
        }
        return true;
    }
    void end(){}
};
#include "../MiniIPMIMatter/PowerHistoryWeb.h"
#include "../MiniIPMIMatter/HistoryClearWeb.h"
int main(){
    loadPowerHistory();assert(historyReady);
    assert(historyMemory.location()==ipmi::RamLocation::Internal && historyRamBytes()==sizeof(ipmi::PowerHistory));
    writePowerHistory(ipmi::HistoryKind::Boot,"Test controller boot",0);
    assert(powerHistory->nextSequence()==2);
    // First stable ON needs 1.2 seconds before becoming confirmed.
    trackPcPower(100,ipmi::PowerState::On,false);
    fakeUs=1500000;trackPcPower(1600,ipmi::PowerState::On,false);
    assert(observedPcOn);
    fakeUs=3601500000ULL;
    // Off while telemetry remains fresh is not confirmed.
    trackPcPower(3601500,ipmi::PowerState::Off,true);
    assert(observedPcOn);
    trackPcPower(3601600,ipmi::PowerState::Off,false);
    fakeUs=3609600000ULL;trackPcPower(3609600,ipmi::PowerState::Off,false);
    assert(!observedPcOn && powerHistory->nextSequence()==4);
    sendPowerHistory();assert(server.code==200);
    assert(server.body.find("\"PC_OFF\"")!=std::string::npos);
    assert(server.body.find("\"session_s\":3608")!=std::string::npos);
    sendPowerHistoryCsv();assert(server.code==200);
    assert(server.headers["Content-Disposition"].find(".csv")!=std::string::npos);
    assert(server.body.find("CONTROLLER_BOOT")!=std::string::npos);
    assert(server.body.find("PC_OFF")!=std::string::npos);
    assert(server.body.find("CURRENT_STATUS")!=std::string::npos);
    assert(server.body.find("Live snapshot; not stored")!=std::string::npos);
    // Three events in the same 8-record group occupy ONE NVS chunk.
    assert(nvs.size()==1);
    assert(nvs.count("ipmi-history/h00"));
    // A low-space event must NOT be committed; the logger suspends its writes.
    fakeFreeEntries=180;
    writePowerHistory(ipmi::HistoryKind::Power,"Web",0);
    assert(!historyWriteHealthy);
    assert(powerHistory->nextSequence()==4);
    sendPowerHistory();assert(server.body.find("\"storage_ok\":false")!=std::string::npos);
    // Reload with free space as though rebooting. No erroneous gap in sequence.
    historyMemory.reset();powerHistory=nullptr;historyReady=false;historyWriteHealthy=true;
    fakeFreeEntries=300;loadPowerHistory();
    assert(powerHistory->nextSequence()==4);
    assert(powerHistory->bootNumber()==3);
    writePowerHistory(ipmi::HistoryKind::Boot,"Controller startup",0);
    assert(historyWriteHealthy && powerHistory->nextSequence()==5);
    assert(nvs.size()==1);
    // History clear can erase only the history namespace and preserve live state.
    nvs["chip-fabric/secret"]={1,2};nvs["ipmi-network/wifi"]={3,4};nvs["ipmi-thermal/latch"]={5};nvs["ipmi-pins/lock"]={6};
    nvs["ipmi-history/e00"]={7}; // legacy data is also removed.
    const size_t before=nvs.size();
    loggedIn=false;clearPowerHistoryWeb();assert(nvs.size()==before);loggedIn=true;
    mutationOK=false;clearPowerHistoryWeb();assert(server.code==403&&nvs.size()==before);mutationOK=true;
    server.confirm="NO";clearPowerHistoryWeb();assert(server.code==403&&nvs.size()==before);server.confirm="YES";
    server.arguments=1;clearPowerHistoryWeb();assert(server.code==400&&nvs.size()==before);server.arguments=0;
    relayActive=true;clearPowerHistoryWeb();assert(server.code==409&&nvs.size()==before);relayActive=false;
    failWrites=true;clearPowerHistoryWeb();assert(server.code==500&&nvs.size()==before&&!historyWriteHealthy);failWrites=false;
    const auto beforeBoot=powerHistory->bootNumber();
    observedPcOn=true;observedPcKnown=true;observedPcStartedUs=fakeUs-1000000;
    clearPowerHistoryWeb();assert(server.code==200&&historyWriteHealthy&&!restartAt);
    assert(nvs.size()==4&&nvs.count("chip-fabric/secret")&&nvs.count("ipmi-network/wifi")&&nvs.count("ipmi-thermal/latch")&&nvs.count("ipmi-pins/lock"));
    assert(observedPcOn&&observedPcSeconds()==1&&powerHistory->bootNumber()==beforeBoot&&powerHistory->nextSequence()==1);
    sendPowerHistory();assert(server.body.find("\"events\":[]")!=std::string::npos);
    writePowerHistory(ipmi::HistoryKind::Power,"Web",0);assert(powerHistory->nextSequence()==2);
    fakeFreeEntries=25;clearPowerHistoryWeb();assert(server.code==200&&!historyWriteHealthy&&nvs.size()==4);
    // Full history still serializes chronologically in bounded chunks.
    fakeFreeEntries=300;clearPowerHistoryWeb();assert(historyWriteHealthy);
    for(unsigned i=0;i<80;++i)writePowerHistory(ipmi::HistoryKind::Power,"Web",0);
    sendPowerHistory();assert(server.code==200);
    assert(server.body.find("\"sequence\":17,")!=std::string::npos);
    assert(server.body.find("\"sequence\":16,")==std::string::npos);
    assert(server.body.find("\"sequence\":80,")!=std::string::npos);
    assert(server.body.find("\"sequence\":17,")<server.body.find("\"sequence\":80,"));
    size_t rows=0,at=0;
    while((at=server.body.find("\"sequence\":",at))!=std::string::npos){++rows;++at;}
    assert(rows==64 && server.body.back()=='}');
    sendPowerHistoryCsv();assert(server.code==200 && server.body.find("CURRENT_STATUS")!=std::string::npos);
    historyMemory.reset();powerHistory=nullptr;historyReady=historyWriteHealthy=false;
    const auto safe=nvs;
    sendPowerHistory();assert(server.code==503);
    sendPowerHistoryCsv();assert(server.code==503);
    clearPowerHistoryWeb();assert(server.code==503 && nvs==safe);
    writePowerHistory(ipmi::HistoryKind::Power,"Web",0);assert(nvs==safe);
    puts("PASS: flash-backed boot/PC events, telemetry-off override, session duration and downloadable CSV");
}

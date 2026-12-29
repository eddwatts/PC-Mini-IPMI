#include <cassert>
#include <cstring>
#include <cstdio>
#include <map>
#include <string>
#include <vector>
#include <cstdint>
#include "nvs_flash.h"
#include "../MiniIPMIMatter/HistoryStorage.h"

std::map<std::string,std::vector<uint8_t>> nvs;
bool historyDedicated=false,historyPartitionReady=true;
size_t fakeFree=128;
esp_err_t nvs_get_stats(const char*,nvs_stats_t *stats){stats->available_entries=fakeFree;stats->free_entries=fakeFree+126;return ESP_OK;}
struct Preferences {
    std::string space;
    bool begin(const char *name,bool,const char *partition=nullptr){space=partition?std::string(partition)+"/"+name:name;return true;}
    bool isKey(const char *key){return nvs.count(space+"/"+key)>0;}
    size_t getBytesLength(const char *key){auto it=nvs.find(space+"/"+key);return it==nvs.end()?0:it->second.size();}
    size_t getBytes(const char *key,void *out,size_t len){auto it=nvs.find(space+"/"+key);if(it==nvs.end()||it->second.size()!=len)return 0;memcpy(out,it->second.data(),len);return len;}
    size_t putBytes(const char *key,const void *data,size_t len){
        if(fakeFree<24)return 0;
        const uint8_t *b=(const uint8_t*)data;nvs[space+"/"+key].assign(b,b+len);
        fakeFree-=12;return len;
    }
    bool remove(const char *key){if(!nvs.erase(space+"/"+key))return false;fakeFree+=3;return true;}
    bool clear(){for(auto it=nvs.begin();it!=nvs.end();){if(it->first.rfind(space+"/",0)==0)it=nvs.erase(it);else ++it;}return true;}
    void end(){}
};
struct String:std::string {using std::string::string;using std::string::operator=;String(std::string s):std::string(s){} String(unsigned n):std::string(std::to_string(n)){} };
static uint64_t fakeUs=0;
int64_t esp_timer_get_time(){return static_cast<int64_t>(fakeUs);}
void logEvent(const char*){}
bool authorised(){return true;}
String jsonText(const char *s){return String("\"")+s+"\"";}
constexpr int CONTENT_LENGTH_UNKNOWN=-1;
struct Server{void send(int,const char*,String){} void sendContent(const char*){} void sendContent(const char*,size_t){} void sendContent(String){} void sendHeader(const char*,const char*){} void setContentLength(int){} }server;
#include "../MiniIPMIMatter/Telemetry.h"
#include "../MiniIPMIMatter/PowerHistoryWeb.h"
int main(){
    // Simulate an existing user with all 64 old NVS keys and only 128 free entries.
    for(unsigned i=0;i<64;++i){
        ipmi::HistoryRecord r{};r.sequence=i+1;r.boot=5;r.kind=uint8_t(ipmi::HistoryKind::Power);
        strcpy(r.detail,"Web");char name[5];ipmi::historyKey(r.sequence%64,name);
        const auto *p=(const uint8_t*)&r;
        nvs[std::string("ipmi-history/")+name].assign(p,p+sizeof(r));
    }
    assert(nvs.size()==64);
    loadPowerHistory();
    assert(historyReady && historyWriteHealthy);
    assert(nvs.size()==8 && fakeFree>128);
    assert(powerHistory->nextSequence()==65 && powerHistory->bootNumber()==7);
    ipmi::HistoryRecord events[ipmi::HISTORY_SLOTS];
    assert(powerHistory->snapshot(events)==64 && events[0].sequence==1);
    // After the migration, a reboot restores every record from compact chunks.
    historyMemory.reset();powerHistory=nullptr;historyReady=false;historyWriteHealthy=true;
    loadPowerHistory();
    assert(powerHistory->snapshot(events)==64 && events[63].sequence==64);
    assert(powerHistory->nextSequence()==65);
    writePowerHistory(ipmi::HistoryKind::Power,"Matter",0);
    assert(historyWriteHealthy && powerHistory->nextSequence()==66);
    assert(powerHistory->snapshot(events)==64 && events[0].sequence==2);
    assert(nvs.size()==8);
    // An interrupted/unwritable migration must never remove the old records.
    nvs.clear();fakeFree=20;
    ipmi::HistoryRecord old{};old.sequence=1;old.boot=1;old.kind=uint8_t(ipmi::HistoryKind::Boot);
    strcpy(old.detail,"Controller startup");
    char legacyKey[5];ipmi::historyKey(1,legacyKey);
    const auto *raw=(const uint8_t*)&old;
    nvs[std::string("ipmi-history/")+legacyKey].assign(raw,raw+sizeof(old));
    historyMemory.reset();powerHistory=nullptr;historyReady=false;historyWriteHealthy=true;
    loadPowerHistory();
    assert(!historyWriteHealthy);
    assert(nvs.size()==1 && nvs.count("ipmi-history/e01"));
    assert(powerHistory->snapshot(events)==1 && events[0].sequence==1);
    // A later boot with available space can safely resume migration.
    fakeFree=128;historyMemory.reset();powerHistory=nullptr;historyReady=false;historyWriteHealthy=true;
    loadPowerHistory();
    assert(historyWriteHealthy);
    assert(nvs.size()==1 && nvs.count("ipmi-history/h00"));
    assert(powerHistory->snapshot(events)==1 && events[0].sequence==1);
    // Move a populated main-namespace into the dedicated partition.
    historyDedicated=true;fakeFree=300;
    historyMemory.reset();powerHistory=nullptr;historyReady=false;historyWriteHealthy=true;
    loadPowerHistory();
    assert(historyWriteHealthy && nvs.count("ipmi_hist/ipmi-history/h00") && !nvs.count("ipmi-history/h00"));
    assert(powerHistory->snapshot(events)==1 && events[0].sequence==1);
    writePowerHistory(ipmi::HistoryKind::Power,"Web",0);
    assert(historyWriteHealthy && !nvs.count("ipmi-history/h00"));
    // A failed destination write must retain all original blobs.
    auto original=nvs.at("ipmi_hist/ipmi-history/h00");
    nvs.clear();nvs["ipmi-history/h00"]=original;fakeFree=20;
    historyMemory.reset();powerHistory=nullptr;historyReady=false;historyWriteHealthy=true;
    loadPowerHistory();
    assert(!historyWriteHealthy && nvs.count("ipmi-history/h00"));
    puts("PASS: space-constrained migration, source retention, reboot restore, interrupted migration and rolling updates");
}

#pragma once
#include <time.h>
#include "PowerHistory.h"
#include "HistoryStorage.h"
#include <nvs_flash.h>
#include "HistoryPartitionCopy.h"
#include "PreferredMemory.h"
#include "JsonChunks.h"

// Set by configureHistoryPartition() before loading history.
extern bool historyDedicated,historyPartitionReady;
static bool openHistory(Preferences &prefs,bool readOnly) {
    return historyPartitionReady && prefs.begin("ipmi-history",readOnly,historyDedicated?"ipmi_hist":nullptr);
}
static bool migrateHistoryPartition() {
    if(!historyDedicated)return true;
    Preferences source,destination;
    // Read-only open distinguishes absent namespace from a new empty one.
    if(!source.begin("ipmi-history",true))return true;
    source.end();
    if(!source.begin("ipmi-history",false))return false;
    if(!openHistory(destination,false)){source.end();return false;}
    const bool ok=copyHistoryPartition(source,destination);
    destination.end();source.end();return ok;
}

ipmi::PreferredObject<ipmi::PowerHistory> historyMemory;
ipmi::PowerHistory *powerHistory=nullptr;
inline const char *historyRamLocation(){return ipmi::ramLocationName(historyMemory.location());}
inline unsigned historyRamBytes(){return unsigned(historyMemory.bytes());}
bool historyReady=false, historyWriteHealthy=true, observedPcOn=false, observedPcKnown=false;
uint64_t observedPcStartedUs=0;
uint32_t pendingPcStateSince=0;
int pendingPcState=-1;

uint32_t utcNow() {
    const time_t now=time(nullptr);
    return now>=1577836800 && uint64_t(now)<=UINT32_MAX ? uint32_t(now):0;
}
uint32_t controllerSeconds() {return uint32_t(esp_timer_get_time()/1000000ULL);}
uint32_t observedPcSeconds() {
    if(!observedPcOn || !observedPcStartedUs)return 0;
    return uint32_t((uint64_t(esp_timer_get_time())-observedPcStartedUs)/1000000ULL);
}
// History is optional. Failure must never prevent Wi-Fi/Matter startup or
// consume the reserve needed for security credentials and network settings.
static bool historyStorageBudget(bool migration=false) {
    nvs_stats_t stats{};
    if(!historyPartitionReady || nvs_get_stats(historyDedicated?"ipmi_hist":"nvs",&stats)!=ESP_OK)return false;
    if(historyDedicated)return stats.available_entries>=32;
    // Migration swaps eight old blobs for one new compact chunk, and then
    // erases the originals. Allow this recovery with a smaller temporary
    // margin so heavily used older devices can migrate without a full erase.
    return migration ? stats.available_entries>=ipmi::HISTORY_NVS_WRITE_HEADROOM+16 :
                       ipmi::historyHasWriteBudget(stats.available_entries);
}
static bool saveHistoryChunk(Preferences &prefs,unsigned group,ipmi::HistoryChunk &chunk,bool migration=false) {
    if(!historyStorageBudget(migration))return false;
    ipmi::sealChunk(chunk);
    char key[5];ipmi::historyChunkKey(group,key);
    return prefs.putBytes(key,&chunk,sizeof(chunk))==sizeof(chunk);
}
static bool readHistoryChunk(Preferences &prefs,unsigned group,ipmi::HistoryChunk &chunk) {
    char key[5];ipmi::historyChunkKey(group,key);
    return prefs.getBytesLength(key)==sizeof(chunk) &&
           prefs.getBytes(key,&chunk,sizeof(chunk))==sizeof(chunk) &&
           ipmi::validChunk(chunk,group);
}
void loadPowerHistory() {
    powerHistory=historyMemory.ensure(); // After Arduino's PSRAM startup.
    if(!powerHistory){
        historyReady=historyWriteHealthy=false;
        logEvent("Power history RAM unavailable; persistent records untouched");
        return;
    }
    Preferences prefs;
    const bool transferred=migrateHistoryPartition();
    if(!transferred)historyWriteHealthy=false;
    if(transferred && openHistory(prefs,false)) {
        bool migrationMayWrite=true;
        for(unsigned group=0;group<ipmi::HISTORY_CHUNK_COUNT;++group) {
            ipmi::HistoryChunk chunk{};
            if(readHistoryChunk(prefs,group,chunk)) {
                for(unsigned i=0;i<ipmi::HISTORY_CHUNK_SIZE;++i){
                    const auto &entry=chunk.entries[i];
                    if(entry.sequence)powerHistory->restore(group*ipmi::HISTORY_CHUNK_SIZE+i,ipmi::expandRecord(entry));
                }
            } else {
                // One-time migration of older 64-key history. Write and
                // verify the compact chunk BEFORE erasing any original key.
                bool haveOld=false;
                for(unsigned i=0;i<ipmi::HISTORY_CHUNK_SIZE;++i) {
                    const unsigned slot=group*ipmi::HISTORY_CHUNK_SIZE+i;
                    char key[5];ipmi::historyKey(slot,key);
                    ipmi::HistoryRecord old{};
                    if(prefs.getBytesLength(key)==sizeof(old) &&
                       prefs.getBytes(key,&old,sizeof(old))==sizeof(old) &&
                       ipmi::validHistoryRecord(old,slot)) {
                        powerHistory->restore(slot,old);
                        chunk.entries[i]=ipmi::compactRecord(old);
                        haveOld=true;
                    }
                }
                if(haveOld) {
                    if(!migrationMayWrite || !saveHistoryChunk(prefs,group,chunk,true) ||
                       !readHistoryChunk(prefs,group,chunk)) {
                        migrationMayWrite=false;historyWriteHealthy=false;
                        continue; // Keep the original keys; never risk history.
                    }
                }
            }
            // When a compact chunk exists, old eXX keys are no longer used.
            // Erasing the old data in groups helps recover NVS during upgrade.
            for(unsigned i=0;i<ipmi::HISTORY_CHUNK_SIZE;++i) {
                char legacy[5];ipmi::historyKey(group*ipmi::HISTORY_CHUNK_SIZE+i,legacy);
                if(prefs.isKey(legacy) && !prefs.remove(legacy))historyWriteHealthy=false;
            }
        }
        prefs.end();
    } else historyWriteHealthy=false;
    powerHistory->startBoot();historyReady=true;
}
void writePowerHistory(ipmi::HistoryKind kind,const char *detail,uint32_t session) {
    if(!powerHistory || !historyReady || !historyWriteHealthy)return;
    const ipmi::HistoryRecord r=powerHistory->next(kind,utcNow(),controllerSeconds(),session,detail);
    const unsigned slot=r.sequence%ipmi::HISTORY_SLOTS;
    const unsigned group=slot/ipmi::HISTORY_CHUNK_SIZE;
    const unsigned offset=slot%ipmi::HISTORY_CHUNK_SIZE;
    Preferences prefs;bool ok=false;
    if(openHistory(prefs,false)) {
        ipmi::HistoryChunk chunk{};
        // A missing group is a blank chunk. An existing corrupt group must
        // never be silently overwritten or damage the other groups.
        char key[5];ipmi::historyChunkKey(group,key);
        if(!prefs.isKey(key) || readHistoryChunk(prefs,group,chunk)) {
            chunk.entries[offset]=ipmi::compactRecord(r);
            ok=saveHistoryChunk(prefs,group,chunk);
        }
        prefs.end();
    }
    if(ok)powerHistory->accept(r);
    else {
        historyWriteHealthy=false; // Stop attempts for this boot.
        logEvent("Power history paused to protect NVS; Matter/settings have priority");
    }
}
// The PC uptime is how long this controller has observed a running PC; a
// reboot of the controller cannot reconstruct an earlier Windows boot time.
void trackPcPower(uint32_t now,ipmi::PowerState hw,bool fresh) {
    const int candidate=hw==ipmi::PowerState::On || fresh ? 1:
                        hw==ipmi::PowerState::Off && !fresh ? 0:-1;
    if(candidate<0){pendingPcState=-1;return;}
    if(candidate!=pendingPcState){pendingPcState=candidate;pendingPcStateSince=now;}
    // Require PLED-off and no fresh telemetry for a full 7 seconds; avoids
    // turning sleep LED blinks into false "PC off" entries.
    if(uint32_t(now-pendingPcStateSince)<(candidate?1200U:7000U))return;
    if(observedPcKnown && observedPcOn==(candidate==1))return;
    const bool wasKnown=observedPcKnown;
    const bool wasOn=observedPcOn;
    const uint32_t elapsed=observedPcSeconds();
    observedPcKnown=true;observedPcOn=candidate==1;
    if(observedPcOn) {
        observedPcStartedUs=uint64_t(esp_timer_get_time());
        writePowerHistory(ipmi::HistoryKind::PcOn,wasKnown?"PC running confirmed":"Running at controller boot",0);
    } else {
        observedPcStartedUs=0;
        if(wasKnown && wasOn)writePowerHistory(ipmi::HistoryKind::PcOff,"PC stopped (PLED + telemetry)",elapsed);
    }
}
uint32_t displayedUtc(const ipmi::HistoryRecord &r) {
    if(r.utc)return r.utc;
    // Backfill events logged before NTP became available during THIS boot.
    const uint32_t now=utcNow(),secs=controllerSeconds();
    if(now && powerHistory && r.boot==powerHistory->bootNumber()-1 && r.uptime_s<=secs)return now-(secs-r.uptime_s);
    return 0;
}
String isoUtc(uint32_t seconds) {
    if(!seconds)return String("");
    time_t epoch=seconds;struct tm broken{};
    if(!gmtime_r(&epoch,&broken))return String("");
    char buf[26];strftime(buf,sizeof(buf),"%Y-%m-%dT%H:%M:%SZ",&broken);
    return String(buf);
}
void sendPowerHistory() {
    if(!authorised())return;
    if(!powerHistory){server.send(503,"application/json","{\"error\":\"Power history RAM unavailable\"}");return;}
    JsonChunks<decltype(server)> json(server);
    json.append(String("{\"controller_uptime_s\":")+String(controllerSeconds())+
       ",\"pc_observed_on\":"+String(observedPcOn?"true":"false")+
       ",\"pc_observed_uptime_s\":"+String(observedPcSeconds())+
       ",\"time_synced\":"+String(utcNow()?"true":"false")+
       ",\"storage_ok\":"+String(historyWriteHealthy?"true":"false")+
       ",\"capacity\":"+String(ipmi::HISTORY_SLOTS)+",\"events\":[");
    powerHistory->visit([&](const ipmi::HistoryRecord &r,unsigned i){
        String row=String(i?",":"")+"{\"sequence\":"+String(r.sequence)+",\"boot\":"+String(r.boot)+
             ",\"utc\":"+jsonText(isoUtc(displayedUtc(r)).c_str())+
             ",\"uptime_s\":"+String(r.uptime_s)+
             ",\"session_s\":"+String(r.pc_session_s)+
             ",\"event\":"+jsonText(ipmi::historyKindName(static_cast<ipmi::HistoryKind>(r.kind)))+
             ",\"detail\":"+jsonText(r.detail)+"}";
        json.append(row);
    });
    json.append(String("]}"));json.finish();
}
void sendPowerHistoryCsv() {
    if(!authorised())return;
    if(!powerHistory){server.send(503,"application/json","{\"error\":\"Power history RAM unavailable\"}");return;}
    server.sendHeader("Content-Disposition","attachment; filename=pc-mini-ipmi-power-history.csv");
    server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server.send(200,"text/csv; charset=utf-8","");
    server.sendContent("sequence,boot,utc,controller_uptime_s,pc_observed_session_s,event,details\r\n");
    powerHistory->visit([&](const ipmi::HistoryRecord &r,unsigned){
        String row=String(r.sequence)+','+String(r.boot)+",\""+isoUtc(displayedUtc(r))+"\","+
           String(r.uptime_s)+','+String(r.pc_session_s)+','+
           ipmi::historyKindName(static_cast<ipmi::HistoryKind>(r.kind))+",\"";
        // CSV escape arbitrary detail text; never allow spreadsheet formula injection.
        const char *msg=r.detail;
        if(*msg=='=' || *msg=='+' || *msg=='-' || *msg=='@' || *msg=='\t')row+='\'';
        while(*msg){if(*msg=='"')row+='"';row+=*msg++;}
        row+="\"\r\n";server.sendContent(row);
    });
    // Snapshot the running session too, rather than waiting for the next PC_OFF.
    String current=String("")+','+String(powerHistory->bootNumber()-1)+",\""+isoUtc(utcNow())+"\","+
       String(controllerSeconds())+','+String(observedPcSeconds())+
       ",CURRENT_STATUS,\"Live snapshot; not stored\"\r\n";
    server.sendContent(current);
    server.sendContent("");
}

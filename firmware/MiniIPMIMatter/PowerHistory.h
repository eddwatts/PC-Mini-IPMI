#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
namespace ipmi {
// Only significant events go to NVS, not a periodic uptime counter.
static constexpr unsigned HISTORY_SLOTS=64;
enum class HistoryKind : uint8_t { Boot=1, PcOn=2, PcOff=3, Power=4, Reset=5, ForceOff=6, ScarabOn=7, ScarabLost=8 };
inline const char *historyKindName(HistoryKind kind) {
    switch(kind) {
        case HistoryKind::Boot:return "CONTROLLER_BOOT";
        case HistoryKind::PcOn:return "PC_ON";
        case HistoryKind::PcOff:return "PC_OFF";
        case HistoryKind::Power:return "POWER_BUTTON";
        case HistoryKind::Reset:return "RESET_BUTTON";
        case HistoryKind::ForceOff:return "FORCE_OFF_BUTTON";
        case HistoryKind::ScarabOn:return "SCARAB_CONNECTED";
        case HistoryKind::ScarabLost:return "SCARAB_LOST";
    }
    return "UNKNOWN";
}
struct HistoryRecord {
    uint32_t magic=0x49504831; // IPH1
    uint32_t sequence=0;
    uint32_t boot=0;
    uint32_t utc=0;       // 0 until an NTP clock is available
    uint32_t uptime_s=0;  // ESP32 uptime since current boot
    uint32_t pc_session_s=0; // observed session duration; populated for PC_OFF
    uint8_t kind=0;
    uint8_t reserved[3]={};
    char detail[36]={};
};
static_assert(sizeof(HistoryRecord)==64,"Change version before changing history record");
inline bool validHistoryRecord(const HistoryRecord &r,unsigned slot) {
    return r.magic==0x49504831 && r.sequence && r.sequence%HISTORY_SLOTS==slot &&
           r.boot && r.kind>=1 && r.kind<=8 &&
           !r.reserved[0] && !r.reserved[1] && !r.reserved[2] &&
           memchr(r.detail,0,sizeof(r.detail));
}
inline void historyKey(unsigned slot,char (&name)[5]) {
    snprintf(name,sizeof(name),"e%02u",slot);
}
class PowerHistory {
    HistoryRecord records[HISTORY_SLOTS]{};
    bool present[HISTORY_SLOTS]{};
    uint32_t maximumSequence=0,maximumBoot=0;
public:
    void restore(unsigned slot,const HistoryRecord &r) {
        if(slot>=HISTORY_SLOTS || !validHistoryRecord(r,slot))return;
        records[slot]=r;present[slot]=true;
        if(r.sequence>maximumSequence)maximumSequence=r.sequence;
        if(r.boot>maximumBoot)maximumBoot=r.boot;
    }
    uint32_t bootNumber() const {return maximumBoot+1;}
    uint32_t nextSequence() const {return maximumSequence+1;}
    HistoryRecord make(HistoryKind kind,uint32_t utc,uint32_t uptime,uint32_t session,const char *detail) const {
        HistoryRecord r;r.sequence=nextSequence();r.boot=bootNumber();r.utc=utc;
        r.uptime_s=uptime;r.pc_session_s=session;r.kind=uint8_t(kind);
        if(detail) {const size_t n=strnlen(detail,sizeof(r.detail)-1);memcpy(r.detail,detail,n);r.detail[n]=0;}
        return r;
    }
    // New boot uses the old maximum + 1 for all its records; caller must pin it
    // by calling startBoot() after restoring the previous boot's slots.
    void startBoot() {++maximumBoot;}
    HistoryRecord next(HistoryKind kind,uint32_t utc,uint32_t uptime,uint32_t session,const char *detail) const {
        HistoryRecord r;r.sequence=nextSequence();r.boot=maximumBoot;r.utc=utc;
        r.uptime_s=uptime;r.pc_session_s=session;r.kind=uint8_t(kind);
        if(detail){const size_t n=strnlen(detail,sizeof(r.detail)-1);memcpy(r.detail,detail,n);r.detail[n]=0;}
        return r;
    }
    bool accept(const HistoryRecord &r) {
        const unsigned slot=r.sequence%HISTORY_SLOTS;
        if(!validHistoryRecord(r,slot)||r.sequence<=maximumSequence)return false;
        present[slot]=true;records[slot]=r;maximumSequence=r.sequence;return true;
    }
    void clearRecords() {
        // Do not change the active boot number or live PC session bookkeeping.
        for(unsigned i=0;i<HISTORY_SLOTS;++i){records[i]=HistoryRecord{};present[i]=false;}
        maximumSequence=0;
    }
    // Called only on the owning Arduino loop. No writes can interleave
    // with these synchronous HTTP handlers. No duplicate array needed.
    template<class Visitor>
    unsigned visit(Visitor visitor) const {
        unsigned n=0;
        const uint32_t first=maximumSequence>=HISTORY_SLOTS?maximumSequence-HISTORY_SLOTS+1:1;
        for(uint32_t seq=first;seq<=maximumSequence && seq>=first;++seq){
            const unsigned slot=seq%HISTORY_SLOTS;
            if(present[slot] && records[slot].sequence==seq)visitor(records[slot],n++);
        }
        return n;
    }
    unsigned snapshot(HistoryRecord (&out)[HISTORY_SLOTS]) const {
        return visit([&](const HistoryRecord &record,unsigned index){out[index]=record;});
    }
};
}

#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include "PowerHistory.h"

namespace ipmi {
// Keep 64 visible events, but use eight small NVS blobs rather than 64 blobs.
// Each compact record occupies 32 bytes instead of 64; the built-in detail
// strings are losslessly represented by an ID. Unknown detail strings are
// deliberately limited to nine characters to protect the Matter NVS reserve.
static constexpr unsigned HISTORY_CHUNK_SIZE=8;
static constexpr unsigned HISTORY_CHUNK_COUNT=HISTORY_SLOTS/HISTORY_CHUNK_SIZE;
static_assert(HISTORY_SLOTS%HISTORY_CHUNK_SIZE==0,"Chunk partition must be exact");
static constexpr uint32_t HISTORY_CHUNK_MAGIC=0x32485049UL; // IPH2
static constexpr uint16_t HISTORY_CHUNK_VERSION=1;

// These exact phrases are the persistent events currently produced by this
// firmware. ID zero holds a short arbitrary (future/custom) source string.
inline const char *historyDetailText(uint8_t code) {
    switch(code) {
        case 1:return "Controller startup";
        case 2:return "PC running confirmed";
        case 3:return "Running at controller boot";
        case 4:return "PC stopped (PLED + telemetry)";
        case 5:return "Fresh telemetry received";
        case 6:return "Telemetry timeout";
        case 7:return "Web";
        case 8:return "Matter";
        default:return nullptr;
    }
}
inline uint8_t historyDetailCode(const char *detail) {
    if(!detail)return 0;
    for(uint8_t code=1;code<=8;++code)if(strcmp(detail,historyDetailText(code))==0)return code;
    return 0;
}
struct CompactHistoryRecord {
    uint32_t sequence=0;
    uint32_t boot=0;
    uint32_t utc=0;
    uint32_t uptime_s=0;
    uint32_t pc_session_s=0;
    uint8_t kind=0;
    uint8_t detailCode=0;
    char detail[10]={};
};
static_assert(sizeof(CompactHistoryRecord)==32,"Compact history record must be 32 bytes");
struct HistoryChunk {
    uint32_t magic=HISTORY_CHUNK_MAGIC;
    uint16_t version=HISTORY_CHUNK_VERSION;
    uint16_t reserved=0;
    CompactHistoryRecord entries[HISTORY_CHUNK_SIZE]{};
    uint32_t checksum=0;
};
static_assert(sizeof(HistoryChunk)==268,"History chunk size changed: review NVS budget");
inline uint32_t chunkHash(const HistoryChunk &chunk) {
    const uint8_t *bytes=reinterpret_cast<const uint8_t*>(&chunk);
    uint32_t h=2166136261UL; // FNV-1a protects against partial/corrupt records.
    for(size_t i=0;i<offsetof(HistoryChunk,checksum);++i){h^=bytes[i];h*=16777619UL;}
    return h;
}
inline CompactHistoryRecord compactRecord(const HistoryRecord &r) {
    CompactHistoryRecord out{};
    out.sequence=r.sequence;out.boot=r.boot;out.utc=r.utc;
    out.uptime_s=r.uptime_s;out.pc_session_s=r.pc_session_s;
    out.kind=r.kind;out.detailCode=historyDetailCode(r.detail);
    if(!out.detailCode) {
        const size_t n=strnlen(r.detail,sizeof(out.detail)-1);
        memcpy(out.detail,r.detail,n);out.detail[n]=0;
    }
    return out;
}
inline HistoryRecord expandRecord(const CompactHistoryRecord &r) {
    HistoryRecord out{};
    out.sequence=r.sequence;out.boot=r.boot;out.utc=r.utc;
    out.uptime_s=r.uptime_s;out.pc_session_s=r.pc_session_s;
    out.kind=r.kind;
    const char *detail=r.detailCode?historyDetailText(r.detailCode):r.detail;
    if(detail) {
        const size_t n=strnlen(detail,sizeof(out.detail)-1);
        memcpy(out.detail,detail,n);out.detail[n]=0;
    }
    return out;
}
inline void sealChunk(HistoryChunk &c) {c.checksum=chunkHash(c);}
inline bool validChunk(const HistoryChunk &c,unsigned chunkIndex) {
    if(chunkIndex>=HISTORY_CHUNK_COUNT || c.magic!=HISTORY_CHUNK_MAGIC ||
       c.version!=HISTORY_CHUNK_VERSION || c.reserved || chunkHash(c)!=c.checksum)return false;
    for(unsigned i=0;i<HISTORY_CHUNK_SIZE;++i){
        const auto &r=c.entries[i];
        if(!r.sequence)continue; // Unused slot.
        if(r.sequence%HISTORY_SLOTS!=chunkIndex*HISTORY_CHUNK_SIZE+i ||
           r.boot==0 || r.kind<1 || r.kind>8 || r.detailCode>8 ||
           !memchr(r.detail,0,sizeof(r.detail)))return false;
    }
    return true;
}
inline void historyChunkKey(unsigned index,char (&key)[5]) {
    snprintf(key,sizeof(key),"h%02u",index);
}
// Fail closed: persistent HISTORY should never crowd out credentials/Matter.
// 176 genuinely available entries are reserved for non-history data. The
// SDK's free_entries includes reserved entries and is not a writable budget.
// 16 further available entries cover a new chunk and blob overhead.
static constexpr unsigned HISTORY_NVS_RESERVED_ENTRIES=176;
static constexpr unsigned HISTORY_NVS_WRITE_HEADROOM=16;
inline bool historyHasWriteBudget(size_t freeEntries) {
    return freeEntries>=HISTORY_NVS_RESERVED_ENTRIES+HISTORY_NVS_WRITE_HEADROOM;
}
} // namespace ipmi

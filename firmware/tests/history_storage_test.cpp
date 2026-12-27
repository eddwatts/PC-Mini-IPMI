#include <cassert>
#include <cstring>
#include <cstdio>
#include "../MiniIPMIMatter/HistoryStorage.h"

int main() {
    assert(sizeof(ipmi::CompactHistoryRecord)==32);
    assert(sizeof(ipmi::HistoryChunk)==268);
    assert(ipmi::historyHasWriteBudget(192));
    assert(!ipmi::historyHasWriteBudget(191));
    char key[5];ipmi::historyChunkKey(7,key);assert(!strcmp(key,"h07"));
    for(unsigned i=1;i<=8;++i){
        ipmi::HistoryRecord r{};r.sequence=i;r.boot=1;r.kind=i;
        strcpy(r.detail,ipmi::historyDetailText(i));
        auto compact=ipmi::compactRecord(r);
        assert(compact.detailCode==i);
        auto decoded=ipmi::expandRecord(compact);
        assert(!strcmp(decoded.detail,r.detail));
    }
    ipmi::HistoryRecord r{};r.sequence=63;r.boot=9;
    r.kind=uint8_t(ipmi::HistoryKind::PcOff);
    strcpy(r.detail,"Custom message with a long detail");
    ipmi::HistoryChunk chunk{};
    chunk.entries[7]=ipmi::compactRecord(r);
    ipmi::sealChunk(chunk);
    assert(ipmi::validChunk(chunk,7));
    auto restored=ipmi::expandRecord(chunk.entries[7]);
    assert(restored.sequence==63 && restored.boot==9);
    assert(!strcmp(restored.detail,"Custom me"));
    chunk.entries[7].boot=42;
    assert(!ipmi::validChunk(chunk,7));
    ipmi::sealChunk(chunk);
    assert(ipmi::validChunk(chunk,7));
    chunk.entries[7].detailCode=9;ipmi::sealChunk(chunk);
    assert(!ipmi::validChunk(chunk,7));
    puts("PASS: 32-byte records, exact detail IDs, chunk checksums, slot checks, NVS reserve");
}

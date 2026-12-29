#pragma once
#include "HistoryStorage.h"
// Called only on the dedicated layout. Copy the known history blobs verbatim,
// verify every copy before removing any source key. On interruption, identical
// destination blobs are accepted; conflicts stop writes and retain the source.
template<class Prefs>
bool copyHistoryPartition(Prefs &source,Prefs &destination) {
    for(unsigned i=0;i<ipmi::HISTORY_CHUNK_COUNT+ipmi::HISTORY_SLOTS;++i) {
        char key[5];
        const bool compact=i<ipmi::HISTORY_CHUNK_COUNT;
        const unsigned slot=compact?i:i-ipmi::HISTORY_CHUNK_COUNT;
        if(compact)ipmi::historyChunkKey(slot,key);else ipmi::historyKey(slot,key);
        if(!source.isKey(key))continue;
        ipmi::HistoryChunk chunk{};
        ipmi::HistoryRecord record{};
        void *buffer=compact?static_cast<void*>(&chunk):static_cast<void*>(&record);
        const size_t len=compact?sizeof(chunk):sizeof(record);
        if(source.getBytesLength(key)!=len || source.getBytes(key,buffer,len)!=len ||
           !(compact?ipmi::validChunk(chunk,slot):ipmi::validHistoryRecord(record,slot)))return false;
        if(!destination.isKey(key) && destination.putBytes(key,buffer,len)!=len)return false;
        uint8_t check[sizeof(ipmi::HistoryChunk)]{};
        if(destination.getBytesLength(key)!=len || destination.getBytes(key,check,len)!=len ||
           memcmp(buffer,check,len)!=0)return false;
    }
    // Don't erase unknown keys in a future/older schema. Removing verified
    // keys one by one is safe even if reset occurs during the cleanup.
    for(unsigned i=0;i<ipmi::HISTORY_CHUNK_COUNT+ipmi::HISTORY_SLOTS;++i) {
        char key[5];
        if(i<ipmi::HISTORY_CHUNK_COUNT)ipmi::historyChunkKey(i,key);
        else ipmi::historyKey(i-ipmi::HISTORY_CHUNK_COUNT,key);
        if(source.isKey(key) && !source.remove(key))return false;
    }
    return true;
}

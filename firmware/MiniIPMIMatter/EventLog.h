#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
namespace ipmi {
struct Event {uint32_t seconds;char text[100];};
class EventLog {
    Event entries[32]{};
    unsigned head=0,count=0;
public:
    // Caller holds eventMux for writes and snapshots on the ESP32.
    void append(uint32_t seconds,const char *message) {
        entries[head].seconds=seconds;
        const size_t n=strnlen(message,sizeof(entries[head].text)-1);
        memcpy(entries[head].text,message,n);entries[head].text[n]=0;
        head=(head+1)%32;if(count<32)++count;
    }
    unsigned snapshot(Event (&out)[32]) const {
        for(unsigned i=0;i<count;++i)out[i]=entries[(head+32-count+i)%32];
        return count;
    }
};
}

#pragma once
#include <stdint.h>
#include <stdio.h>
extern uint32_t fakeMillis;
inline uint32_t millis(){return fakeMillis;}
inline void delay(uint32_t ms){fakeMillis+=ms;}
struct FakeSerial {
    template<typename... Args> void printf(const char* fmt,Args... args){::printf(fmt,args...);}
};
struct FakeEsp {
    unsigned getFreeHeap(){return 45000;}
    unsigned getMinFreeHeap(){return 40000;}
    unsigned getMaxAllocHeap(){return 22000;}
    unsigned getFreePsram(){return 1500000;}
    unsigned getMinFreePsram(){return 1400000;}
    unsigned getMaxAllocPsram(){return 1300000;}
};
extern FakeSerial Serial;
extern FakeEsp ESP;

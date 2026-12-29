#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stddef.h>
#include <string>
using String=std::string;
struct MemoryFakeEsp {
    bool external=true;
    unsigned getHeapSize(){return 330000;}
    unsigned getFreeHeap(){return 130592;}
    unsigned getMinFreeHeap(){return 59664;}
    unsigned getMaxAllocHeap(){return 32756;}
    unsigned getFlashChipSize(){return 4194304;}
    unsigned getPsramSize(){return external?2097152:0;}
    unsigned getFreePsram(){return external?1800000:0;}
    unsigned getMinFreePsram(){return external?1700000:0;}
    unsigned getMaxAllocPsram(){return external?1600000:0;}
} extern ESP;
struct MemoryFakeSerial {
    std::string text;
    template<class... Args>void printf(const char *fmt,Args... args){
        char line[512];int n=snprintf(line,sizeof(line),fmt,args...);
        if(n>0 && size_t(n)<sizeof(line))text+=line;
    }
} extern Serial;

#pragma once
#include "MatterLifecyclePolicy.h"
namespace ipmi {
struct MatterQrId {uint16_t vid,pid;};
constexpr char MATTER_BASE38[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-.";
// Standard commissioning payload, version 0, standard flow, no optional TLV.
// Matter packs fields LSB-first into eleven bytes and then Base38 encodes.
inline void matterQrPayload(MatterQrId id,MatterCredentials c,bool ble,char (&out)[23]) {
    uint8_t bytes[11]{};unsigned bit=0;
    auto put=[&](uint32_t value,unsigned width){
        for(unsigned i=0;i<width;++i,++bit)if(value&(1UL<<i))bytes[bit/8]|=1U<<(bit%8);
    };
    put(0,3);put(id.vid,16);put(id.pid,16);put(0,2);put(ble?6:4,8);
    put(c.discriminator,12);put(c.passcode,27);put(0,4);
    memcpy(out,"MT:",3);unsigned pos=3;
    for(unsigned i=0;i<11;i+=3){
        uint32_t n=bytes[i]|uint32_t(bytes[i+1])<<8;
        if(i+2<11)n|=uint32_t(bytes[i+2])<<16;
        for(unsigned j=0;j<(i+2<11?5:4);++j){out[pos++]=MATTER_BASE38[n%38];n/=38;}
    }
    out[pos]=0;
}
inline bool matterQrFromUrl(const char *url,char (&code)[23]) {
    // SDK percent-encodes the colon; Base38 characters are URL-unreserved.
    const char *start=strstr(url,"MT%3A");
    if(start)start+=5;
    else {start=strstr(url,"MT:");if(!start)return false;start+=3;}
    if(strlen(start)!=19)return false;
    for(unsigned i=0;i<19;++i)if(!strchr(MATTER_BASE38,start[i]))return false;
    memcpy(code,"MT:",3);memcpy(code+3,start,20);return true;
}
inline bool matterQrReadId(const char (&code)[23],MatterQrId &id) {
    uint64_t bits=0;
    for(unsigned group=0;group<2;++group){
        uint32_t n=0,mul=1;
        for(unsigned i=0;i<5;++i){
            const char *p=strchr(MATTER_BASE38,code[3+group*5+i]);
            if(!p || !*p)return false;
            n+=uint32_t(p-MATTER_BASE38)*mul;mul*=38;
        }
        if(n>0xffffff)return false;
        bits|=uint64_t(n)<<(24*group);
    }
    if(bits&7U)return false;
    id={uint16_t(bits>>3),uint16_t(bits>>19)};return true;
}
}

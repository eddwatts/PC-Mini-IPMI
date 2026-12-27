#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

namespace ipmi {
struct Telemetry {
    float cpuLoad=-1, cpuTemp=-1, gpuLoad=-1, gpuTemp=-1;
    float ramUsed=-1, ramTotal=-1, vramUsed=-1, vramTotal=-1;
    float netDown=-1, netUp=-1;
    char netType[16] = "", netSpeed[32] = "";
    uint32_t lastUpdate=0;
    bool received=false;
    bool fresh(uint32_t now, uint32_t timeout) const {
        return received && uint32_t(now-lastUpdate)<timeout;
    }
};

inline bool number(const char *s, float &out, float maximum) {
    if (!s || !*s) return false;
    char *end=nullptr;
    float v=strtof(s, &end);
    if (end==s || *end || !isfinite(v) || (v<0 && v!=-1) || v>maximum) return false;
    out=v;
    return true;
}
inline bool pair(char *s, float &used, float &total) {
    char *slash=strchr(s,'/');
    if (!slash) return false;
    *slash++='\0';
    if (!number(s,used,65536) || !number(slash,total,65536)) return false;
    return used<0 || total<0 || (total>0 && used<=total);
}
inline void copyText(char *dst, size_t cap, const char *src) {
    size_t n=0;
    while (*src && n+1<cap) {
        unsigned char c=*src++;
        if (c>=32 && c!=127) dst[n++]=char(c);
    }
    dst[n]='\0';
}

// Parse a whole snapshot, then commit. Partial/duplicate/malformed packets
// cannot refresh the heartbeat or leave a mix of old and new sensor values.
inline bool parseTelemetry(char *line, uint32_t now, Telemetry &current) {
    Telemetry next;
    uint16_t seen=0;
    char *save=nullptr;
    for (char *t=strtok_r(line,",",&save); t; t=strtok_r(nullptr,",",&save)) {
        char *colon=strchr(t,':');
        if (!colon) return false;
        *colon++='\0';
        unsigned bit=0;
        bool ok=true;
        if (!strcmp(t,"CPU")) {bit=1;ok=number(colon,next.cpuLoad,100);}
        else if (!strcmp(t,"CPUT")) {bit=2;ok=number(colon,next.cpuTemp,200);}
        else if (!strcmp(t,"GPU")) {bit=4;ok=number(colon,next.gpuLoad,100);}
        else if (!strcmp(t,"GPUT")) {bit=8;ok=number(colon,next.gpuTemp,200);}
        else if (!strcmp(t,"VRAM")) {bit=16;ok=pair(colon,next.vramUsed,next.vramTotal);}
        else if (!strcmp(t,"RAM")) {bit=32;ok=pair(colon,next.ramUsed,next.ramTotal);}
        else if (!strcmp(t,"NET")) {bit=64;copyText(next.netType,sizeof(next.netType),colon);}
        else if (!strcmp(t,"SPEED")) {bit=128;copyText(next.netSpeed,sizeof(next.netSpeed),colon);}
        else if (!strcmp(t,"DOWN")) {bit=256;ok=number(colon,next.netDown,1000000);}
        else if (!strcmp(t,"UP")) {bit=512;ok=number(colon,next.netUp,1000000);}
        // Future extra keys can be ignored, but never count toward validity.
        if (!ok || (bit && (seen&bit))) return false;
        seen|=bit;
    }
    if (seen!=1023) return false;
    next.lastUpdate=now;
    next.received=true;
    current=next;
    return true;
}

template<size_t Capacity> class LineReceiver {
    char data[Capacity]{};
    size_t length=0;
    bool dropping=false;
public:
    void reset() {length=0;dropping=false;}
    // Returns one complete line or nullptr. Oversized lines are discarded.
    char *push(char c) {
        if (c=='\r' || c=='\n') {
            if (dropping) {reset();return nullptr;}
            if (!length) return nullptr;
            data[length]='\0';length=0;return data;
        }
        if (dropping) return nullptr;
        if (static_cast<unsigned char>(c)<32) {dropping=true;return nullptr;}
        if (length+1>=Capacity) {dropping=true;return nullptr;}
        data[length++]=c;
        return nullptr;
    }
};
enum class PowerState { Unknown, Transition, Off, On, Blinking };
inline const char *powerName(PowerState s) {
    switch(s) {
        case PowerState::Off:return "off";
        case PowerState::On:return "on";
        case PowerState::Blinking:return "blinking";
        case PowerState::Transition:return "transition";
        default:return "unknown";
    }
}
inline bool permits(const char *action, PowerState state) {
    if (!strcmp(action,"on")) return state==PowerState::Off;
    if (!strcmp(action,"shutdown") || !strcmp(action,"forceoff") || !strcmp(action,"reset"))
        return state==PowerState::On;
    return false;
}
} // namespace ipmi

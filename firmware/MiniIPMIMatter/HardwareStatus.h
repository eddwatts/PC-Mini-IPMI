#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stddef.h>
#include "PinSettings.h"
namespace ipmi {
// Read-only, sampled GPIO registers. Output latches are commanded values,
// not confirmation that the optocoupler, LED, relay or PC actually responded.
struct HardwareSignal {
    uint8_t gpio=0;
    int8_t level=-1; // unknown/disabled
};
inline HardwareSignal sampledSignal(uint8_t pin,bool available,uint32_t low,uint32_t high) {
    if(!available || !safeS3Pin(pin))return {pin,-1};
    return {pin,int8_t(((pin<32?low:high) & (pin<32?pinMaskLow(pin):pinMaskHigh(pin)))!=0)};
}
inline const char *levelJson(int8_t level) {return level==0?"0":level==1?"1":"null";}
inline const char *activeJson(HardwareSignal s,bool activeLow) {
    return s.level<0?"null":(s.level!=int(activeLow)?"true":"false");
}
inline const char *boolJson(bool yes){return yes?"true":"false";}
struct PixelCommand {
    uint8_t gpio=0,red=0,green=0,blue=0,brightness=0;
    bool known=false;
};
inline PixelCommand commandedPixel(uint8_t gpio,uint32_t packed,uint8_t brightness) {
    if(packed>0xffffff || brightness==255)return {gpio,0,0,0,0,false};
    return {gpio,uint8_t(((packed>>16)&255)*brightness/255),
                 uint8_t(((packed>>8)&255)*brightness/255),
                 uint8_t((packed&255)*brightness/255),brightness,true};
}
}

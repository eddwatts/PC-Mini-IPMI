#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "FeedbackPolicy.h"
namespace ipmi {
// Palette IDs are persisted in NVS: append colours, never reorder existing IDs.
struct NamedColour {const char *name; FeedbackColor rgb;};
static constexpr NamedColour STATUS_PALETTE[] = {
    {"Red", {255,0,0}}, {"Orange", {255,100,0}}, {"Amber", {255,185,0}},
    {"Yellow", {255,255,0}}, {"Lime", {128,255,0}}, {"Green", {0,255,0}},
    {"Mint", {0,255,135}}, {"Teal", {0,190,165}}, {"Cyan", {0,255,255}},
    {"Sky blue", {0,160,255}}, {"Blue", {0,0,255}}, {"Indigo", {85,0,255}},
    {"Purple", {180,0,255}}, {"Pink", {255,0,150}}, {"White", {255,255,255}}
};
static constexpr size_t STATUS_PALETTE_COUNT=sizeof(STATUS_PALETTE)/sizeof(STATUS_PALETTE[0]);
static constexpr size_t STATUS_COUNT=9;
struct StatusColours {
    uint32_t magic=0x49504331; // IPC1: separate from all GPIO/identity records
    uint8_t choices[STATUS_COUNT]={8,0,14,10,12,5,1,10,12};
    uint8_t reserved[3]={};
};
static_assert(sizeof(StatusColours)==16,"Version the colour record before changing its size");
inline bool validStatusColours(const StatusColours &c) {
    if(c.magic!=0x49504331)return false;
    for(unsigned i=0;i<STATUS_COUNT;++i)if(c.choices[i]>=STATUS_PALETTE_COUNT)return false;
    for(unsigned i=0;i<3;++i)if(c.reserved[i])return false;
    return true;
}
inline bool decodeStatusColours(const void *bytes,size_t size,StatusColours &output) {
    if(size!=sizeof(StatusColours) || !bytes)return false;
    StatusColours candidate;memcpy(&candidate,bytes,size);
    if(!validStatusColours(candidate))return false;
    output=candidate;return true;
}
inline FeedbackColor configuredColour(FeedbackState state,const StatusColours &settings) {
    const unsigned index=static_cast<unsigned>(state);
    if(index>=STATUS_COUNT || !validStatusColours(settings))return {255,255,255};
    return STATUS_PALETTE[settings.choices[index]].rgb;
}
inline FeedbackStatus applyStatusColours(FeedbackStatus status,const StatusColours &settings) {
    status.color=configuredColour(status.state,settings);
    return status;
}
}

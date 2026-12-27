#pragma once
#include "PowerPolicy.h"
namespace ipmi {
inline const char *matterAction(unsigned id,bool on) {
    if(id==1)return on?"on":"shutdown";
    if(id==2 && on)return "reset";
    if(id==3 && on)return "forceoff";
    return nullptr;
}
inline const char *matterQueueError(unsigned id,bool on,bool enabled,bool busy,
                                   PowerState power,uint32_t age,uint32_t maxAge) {
    const char *action=matterAction(id,on);
    if(!action)return (id==2 || id==3) && !on?nullptr:"refused: unsupported command";
    if(age>maxAge)return "refused: sensed state too old";
    switch(powerDecision(action,power,enabled,busy,id==1)) {
        case PowerDecision::Disabled:return "refused: power control locked";
        case PowerDecision::Unstable:return "refused: PLED state uncertain";
        case PowerDecision::Busy:return "refused: action, cooldown or maintenance";
        case PowerDecision::Mismatch:return "refused: power state does not match request";
        default:return nullptr;
    }
}
inline bool matterMayQueue(unsigned id,bool on,bool enabled,bool busy,
                           PowerState power,uint32_t age,uint32_t maxAge) {
    return !matterQueueError(id,on,enabled,busy,power,age,maxAge);
}
inline bool matterTemperature(float value,bool fresh,int16_t &raw) {
    if(!fresh || !isfinite(value) || value<0 || value>327.67f)return false;
    raw=int16_t(lroundf(value*100));return true;
}
}

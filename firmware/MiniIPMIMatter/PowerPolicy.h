#pragma once
#include "Telemetry.h"
namespace ipmi {
enum class PowerDecision {Disabled,Unstable,Busy,Mismatch,NoChange,Pulse};
inline PowerDecision powerDecision(const char *action, PowerState state,
                                  bool enabled,bool busy,bool idempotent) {
    if(!enabled)return PowerDecision::Disabled;
    if(state!=PowerState::On && state!=PowerState::Off)return PowerDecision::Unstable;
    if(idempotent && ((!strcmp(action,"on") && state==PowerState::On) ||
                     (!strcmp(action,"shutdown") && state==PowerState::Off)))
        return PowerDecision::NoChange;
    if(busy)return PowerDecision::Busy;
    return permits(action,state)?PowerDecision::Pulse:PowerDecision::Mismatch;
}
}

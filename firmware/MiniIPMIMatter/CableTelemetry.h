#pragma once
#include "ThermalProtection.h"
// USB export cannot affect thermal thresholds, shutdown, or the protection latch.
namespace ipmi {
inline long cableTenths(const ThermalProbe& probe,bool monitoringEnabled){
    // -1 = disabled/absent/unavailable; -2 = configured sensor fault.
    // Never send a cached temperature after the probe has failed.
    if(!monitoringEnabled)return -1;
    if(probe.state==ProbeState::Fault)return -2;
    if(probe.state!=ProbeState::Active || !isfinite(probe.tempC) || probe.tempC<0.0f || probe.tempC>150.0f)return -1;
    return lroundf(probe.tempC*10.0f);
}
}

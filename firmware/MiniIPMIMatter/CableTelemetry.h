#pragma once
#include "ThermalProtection.h"
// USB export cannot affect thermal thresholds, shutdown, or the protection latch.
namespace ipmi {
inline long cableTenths(const ThermalProbe& probe,bool monitoringEnabled){
    if(!monitoringEnabled || probe.state!=ProbeState::Active || !isfinite(probe.tempC) || probe.tempC<0.0f || probe.tempC>150.0f)return -1;
    return lroundf(probe.tempC*10.0f);
}
}

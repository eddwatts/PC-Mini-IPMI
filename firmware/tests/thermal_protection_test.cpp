#include <cassert>
#include <cmath>
#include <iostream>
#include "ThermalProtection.h"
int main(){
    ipmi::ThermalSettings t;ipmi::PinSettings p;
    assert(sizeof(ipmi::ThermalSettings)==12); // existing NVS record layout
    assert(!ipmi::thermalProtectionEnabled(t)&&!ipmi::thermalAutoShutdown(t));
    assert(t.sensorTypeA==ipmi::THERMISTOR_DISABLED && t.sensorTypeB==ipmi::THERMISTOR_DISABLED);
    assert(!ipmi::thermalSettingsError(t,p));
    assert(std::abs(ipmi::ntcCelsius(1650)-25.0f)<0.4f);
    assert(std::isnan(ipmi::ntcCelsius(3100))&&std::isnan(ipmi::ntcCelsius(0)));
    assert(std::abs(ipmi::ntcCelsius(1650,ipmi::THERMISTOR_104GT2)-25.f)<0.4f);
    assert(ipmi::ntcCelsius(800,ipmi::THERMISTOR_104GT2)<ipmi::ntcCelsius(800,ipmi::THERMISTOR_B3950));
    ipmi::ThermalMonitor inactive;
    for(unsigned n=1;n<=6;++n)inactive.update(0,0,n*500,t);
    assert(inactive.level==ipmi::ThermalLevel::Disabled&&!inactive.emergency);
    assert(inactive.probes[0].state==ipmi::ProbeState::Disabled);
    // Legacy 0/1 NVS option values still mean monitoring on and keep the old shutdown setting.
    t.options=0;assert(ipmi::thermalProtectionEnabled(t)&&!ipmi::thermalAutoShutdown(t));
    t.options=1;assert(ipmi::thermalProtectionEnabled(t)&&ipmi::thermalAutoShutdown(t));
    t.options=2;assert(!ipmi::thermalProtectionEnabled(t)&&!ipmi::thermalAutoShutdown(t));
    t.options=3;assert(ipmi::thermalSettingsError(t,p)); // cutoff while disabled is invalid
    t.options=4;assert(ipmi::thermalSettingsError(t,p)); // unknown bits
    ipmi::setThermalOptions(t,true,false);
    assert(!ipmi::thermalSettingsError(t,p)); // monitoring on with both probes disabled is valid
    ipmi::ThermalMonitor noProbes;
    for(unsigned n=1;n<=8;++n)noProbes.update(0,3100,n*500,t);
    assert(noProbes.level==ipmi::ThermalLevel::Offline&&!noProbes.emergency);
    assert(noProbes.probes[0].state==ipmi::ProbeState::Disabled);
    ipmi::setThermalOptions(t,true,true);assert(ipmi::thermalSettingsError(t,p)); // cannot arm with no sensors
    ipmi::setThermalOptions(t,true,false);
    t.sensorTypeA=ipmi::THERMISTOR_104GT2;
    t.sensorTypeB=ipmi::THERMISTOR_DISABLED;
    assert(!ipmi::thermalSettingsError(t,p));
    ipmi::ThermalMonitor single;
    for(unsigned n=1;n<=3;++n)single.update(800,0,n*500,t);
    assert(single.probes[0].state==ipmi::ProbeState::Active);
    assert(single.probes[1].state==ipmi::ProbeState::Disabled);
    assert(single.level==ipmi::ThermalLevel::Normal);
    for(unsigned n=4;n<=6;++n)single.update(3100,0,n*500,t);
    assert(single.probes[0].state==ipmi::ProbeState::Fault);
    assert(single.probes[1].state==ipmi::ProbeState::Disabled);
    assert(single.level==ipmi::ThermalLevel::Fault);
    // Missing configured sensor at boot must fault, not silently auto-disable.
    ipmi::ThermalMonitor notInstalled;
    for(unsigned n=1;n<=3;++n)notInstalled.update(3100,0,n*500,t);
    assert(notInstalled.probes[0].state==ipmi::ProbeState::Fault);
    assert(notInstalled.level==ipmi::ThermalLevel::Fault);
    ipmi::ThermalMonitor shorted;
    for(unsigned n=1;n<=3;++n)shorted.update(0,0,n*500,t);
    assert(shorted.probes[0].state==ipmi::ProbeState::Fault);
    assert(!shorted.emergency); // short from startup: raise fault, not unverified shutdown
    ipmi::ThermalMonitor shortAfterGood;
    for(unsigned n=1;n<=3;++n)shortAfterGood.update(1650,0,n*500,t);
    shortAfterGood.update(0,0,2000,t);
    assert(shortAfterGood.emergency);
    // B-only must work and A should never create spurious faults.
    t.sensorTypeA=ipmi::THERMISTOR_DISABLED;t.sensorTypeB=ipmi::THERMISTOR_B3950;
    ipmi::ThermalMonitor bOnly;
    for(unsigned n=1;n<=3;++n)bOnly.update(0,1650,n*500,t);
    assert(bOnly.probes[0].state==ipmi::ProbeState::Disabled && bOnly.probes[1].state==ipmi::ProbeState::Active);
    // Two sensors can independently select different curves.
    t.sensorTypeA=ipmi::THERMISTOR_B3950;t.sensorTypeB=ipmi::THERMISTOR_104GT2;
    ipmi::ThermalMonitor mixed;
    for(unsigned n=1;n<=3;++n)mixed.update(800,800,n*500,t);
    assert(mixed.probes[0].tempC>mixed.probes[1].tempC+1.0f);
    t.sensorTypeB=3;assert(ipmi::thermalSettingsError(t,p));t.sensorTypeB=ipmi::THERMISTOR_104GT2;
    t.gpioA=4;assert(ipmi::thermalSettingsError(t,p));t.gpioA=1;
    t.gpioB=1;assert(ipmi::thermalSettingsError(t,p));t.gpioB=2;
    t.sensorTypeB=ipmi::THERMISTOR_DISABLED;t.gpioB=1;
    assert(!ipmi::thermalSettingsError(t,p)); // disabled channel can share a pin: never read/driven
    t.gpioB=2;
    // High temperature still latches when monitoring and the probe are enabled.
    ipmi::ThermalMonitor m;
    for(unsigned n=1;n<=3;++n)m.update(1650,0,n*500,t);
    m.update(440,0,2000,t);m.update(440,0,2500,t);
    assert(m.emergency && m.level==ipmi::ThermalLevel::Critical);
    // Open circuit after a last valid 68 C is a critical monitoring loss.
    ipmi::setThermalOptions(t,true,true);
    t.warningC=55;t.criticalC=70;t.sensorTypeA=ipmi::THERMISTOR_B3950;
    auto adcFor=[](float target)->unsigned{
      unsigned best=75;float diff=1e6f;
      for(unsigned mv=76;mv<2990;++mv){
        const float c=ipmi::ntcCelsius(mv);
        if(std::isfinite(c)&&std::abs(c-target)<diff){diff=std::abs(c-target);best=mv;}
      }return best;
    };
    ipmi::ThermalMonitor hotThenOpen;
    const unsigned at68=adcFor(68.0f);
    for(unsigned n=1;n<=3;++n)hotThenOpen.update(at68,0,n*500,t);
    assert(hotThenOpen.level==ipmi::ThermalLevel::Warning);
    hotThenOpen.update(3100,0,2000,t);
    hotThenOpen.update(3100,0,2500,t);
    assert(!hotThenOpen.emergency);
    hotThenOpen.update(3100,0,3000,t);
    assert(hotThenOpen.probes[0].faultWhileHot);
    assert(hotThenOpen.level==ipmi::ThermalLevel::Critical && hotThenOpen.emergency);
    for(unsigned n=7;n<=9;++n)hotThenOpen.update(adcFor(33),0,n*500,t);
    assert(hotThenOpen.probes[0].state==ipmi::ProbeState::Active);
    assert(!hotThenOpen.probes[0].faultWhileHot);
    assert(hotThenOpen.emergency); // persistent incident until manually cleared
    // A cold probe failing still raises FAULT but not an unverified shutdown.
    ipmi::ThermalMonitor coldThenOpen;
    for(unsigned n=1;n<=3;++n)coldThenOpen.update(adcFor(35),0,n*500,t);
    for(unsigned n=4;n<=6;++n)coldThenOpen.update(3100,0,n*500,t);
    assert(coldThenOpen.level==ipmi::ThermalLevel::Fault && !coldThenOpen.emergency);
    // Sustained 100 C/min must warn BEFORE reaching the 55 C absolute limit.
    ipmi::ThermalMonitor rising;
    for(unsigned n=1;n<=22;++n){
      const float temp=30.0f+float(n-1)*(100.0f/120.0f); // 0.5 s steps
      rising.update(adcFor(temp),0,n*500,t);
    }
    assert(rising.probes[0].tempC<55.0f);
    assert(rising.level==ipmi::ThermalLevel::Warning);
    // The 12-byte settings layout is still the old NVS layout.
    assert(sizeof(ipmi::ThermalSettings)==12);
    ipmi::setThermalOptions(t,false,false);
    m.update(440,0,3000,t);
    assert(!m.emergency && m.level==ipmi::ThermalLevel::Disabled);
    std::cout<<"PASS: disabled/master states, optional and expected sensors, faults, dual curves and 12-byte legacy NVS\n";
}

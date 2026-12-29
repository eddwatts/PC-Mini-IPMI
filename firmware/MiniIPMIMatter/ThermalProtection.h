#pragma once
#include <stdint.h>
#include <math.h>
#include "PinSettings.h"

namespace ipmi {
// External 100k NTC B3950 from ADC GPIO to GND, 100k 1% pull-up to 3.3V.
// With no NTC fitted, the pull-up holds the ADC near the supply rail.
static constexpr float NTC_PULLUP_OHMS = 100000.0f;
static constexpr float NTC_NOMINAL_OHMS = 100000.0f;
// Sensor curves use the 25/85C nominal beta approximation.
static constexpr uint8_t THERMISTOR_B3950 = 0;
static constexpr uint8_t THERMISTOR_104GT2 = 1;
static constexpr uint8_t THERMISTOR_DISABLED = 2;
static constexpr uint8_t THERMAL_AUTO_SHUTDOWN_BIT=1, THERMAL_DISABLED_BIT=2;
inline float thermistorBeta(uint8_t type) {return type==THERMISTOR_104GT2?4267.0f:3950.0f;}
inline const char *thermistorName(uint8_t type) {
    return type==THERMISTOR_DISABLED?"Disabled":type==THERMISTOR_104GT2?"Semitec 104GT-2 (B4267)":"100K NTC (B3950)";
}
static constexpr float NTC_SUPPLY_MV = 3300.0f;
static constexpr uint32_t NTC_SAMPLE_INTERVAL_MS = 500;

enum class ProbeState : uint8_t {Absent, Active, Fault, Disabled};
enum class ThermalLevel : uint8_t {Offline, Normal, Warning, Fault, Critical, Disabled};
struct ThermalSettings {
    uint32_t magic=0x49505431; // IPT1, versioned, separate NVS namespace
    uint8_t gpioA=1,gpioB=2;
    uint8_t warningC=55,criticalC=70;
    uint8_t riseTenthsCPerSec=3; // default sustained rise warning 0.3 C/s (18 C/min); no shutdown from rise alone
    // Bit 0 = experimental automatic shutdown; bit 1 = monitoring disabled.
    // Older NVS records stored autoShutdown=0/1 here, so they remain valid
    // with monitoring enabled and their existing shutdown setting preserved.
    uint8_t options=THERMAL_DISABLED_BIT; // new installs: monitoring and cutoff off
    // Reuse the two bytes previously reserved (both zero in older firmware).
    // This retains the same 12-byte NVS record, without an erase or migration.
    uint8_t sensorTypeA=THERMISTOR_DISABLED,sensorTypeB=THERMISTOR_DISABLED;
};
static_assert(sizeof(ThermalSettings)==12,"Version the thermal settings record when changing layout");
inline bool thermalProtectionEnabled(const ThermalSettings &t) {return !(t.options & THERMAL_DISABLED_BIT);}
inline bool thermalAutoShutdown(const ThermalSettings &t) {return (t.options & THERMAL_AUTO_SHUTDOWN_BIT)!=0;}
inline void setThermalOptions(ThermalSettings &t,bool enabled,bool shutdown) {
    t.options=(enabled?0:THERMAL_DISABLED_BIT)|(shutdown?THERMAL_AUTO_SHUTDOWN_BIT:0);
}
inline bool adc1Pin(uint8_t pin) {return pin==1 || pin==2 || (pin>=4 && pin<=10);}
inline const char *thermalSettingsError(const ThermalSettings &t,const PinSettings &p) {
    if(t.magic!=0x49505431 || t.sensorTypeA>THERMISTOR_DISABLED ||
       t.sensorTypeB>THERMISTOR_DISABLED || (t.options & ~uint8_t(3)) ||
       (thermalAutoShutdown(t) && (!thermalProtectionEnabled(t) ||
          (t.sensorTypeA==THERMISTOR_DISABLED && t.sensorTypeB==THERMISTOR_DISABLED))) ||
       t.warningC<30 || t.warningC>100 || t.criticalC<=t.warningC+4 ||
       t.criticalC>110 || t.riseTenthsCPerSec<1 || t.riseTenthsCPerSec>100)
        return "Invalid thermal settings or temperature thresholds";
    const bool a=thermalProtectionEnabled(t) && t.sensorTypeA!=THERMISTOR_DISABLED;
    const bool b=thermalProtectionEnabled(t) && t.sensorTypeB!=THERMISTOR_DISABLED;
    if((a && t.gpioA==10) || (b && t.gpioB==10))
        return "GPIO10 is reserved for the PSU emergency trip output";
    if((a && !adc1Pin(t.gpioA)) || (b && !adc1Pin(t.gpioB)) || (a && b && t.gpioA==t.gpioB))
        return "Choose different supported ADC1 GPIOs for enabled thermistors (1, 2, 4-10; not GPIO3)";
    const uint8_t used[]={p.power,p.reset,p.pled,p.hdd,p.rgb,p.externalRgb,p.casePled,p.casePower};
    for(uint8_t u:used)if((a && t.gpioA==u) || (b && t.gpioB==u))
        return "Thermistor ADC pin conflicts with a control, LED or sensing GPIO";
    return nullptr;
}
// Return NAN if the circuit is open/short or outside the useful ADC range.
// ESP32-S3 11dB ADC is specified to about 3100mV, so a floating/unfitted
// NTC pulled to 3.3V saturates near this value (not an exact 3300mV).
inline float ntcCelsius(uint32_t mv,uint8_t type=THERMISTOR_B3950) {
    if(mv<75 || mv>=2990 || mv>=NTC_SUPPLY_MV)return NAN;
    const float r=NTC_PULLUP_OHMS*float(mv)/(NTC_SUPPLY_MV-float(mv));
    if(r<=0 || !isfinite(r))return NAN;
    const float kelvin=1.0f/(1.0f/298.15f+logf(r/NTC_NOMINAL_OHMS)/thermistorBeta(type));
    const float c=kelvin-273.15f;
    return isfinite(c) && c>=-10.0f && c<=150.0f?c:NAN;
}
struct ThermalProbe {
    ProbeState state=ProbeState::Absent;
    uint16_t lastMillivolts=0;
    float tempC=NAN, riseCps=0.0f;
    float previousC=NAN;
    uint32_t previousAt=0;
    uint8_t validStreak=0,invalidStreak=0,criticalStreak=0;
    bool everActive=false, faultWhileHot=false;
    float lastGoodC=NAN;
    float quickAnchorC=NAN, slowAnchorC=NAN;
    uint32_t quickAnchorAt=0,slowAnchorAt=0, riseHoldUntil=0;
    void observe(uint32_t mv,uint32_t now,uint8_t warning,uint8_t critical,uint8_t sensorType) {
        // A disabled or intentionally absent probe is not a fault.
        if(sensorType==THERMISTOR_DISABLED){*this=ThermalProbe{};state=ProbeState::Disabled;return;}
        lastMillivolts=mv>65535?65535:uint16_t(mv);
        const float c=ntcCelsius(mv,sensorType);
        if(!isfinite(c)) {
            validStreak=0;criticalStreak=0;
            if(invalidStreak<255)++invalidStreak;
            if(invalidStreak>=3) {
                // An explicitly configured sensor is expected to be fitted,
                // even at startup. Only a disabled channel is intentionally absent.
                // A failed probe after reaching the warning threshold is a
                // critical *loss of protection*, not merely an offline sensor.
                // Keep lastGoodC until healthy readings are re-established.
                if(everActive && isfinite(lastGoodC) && lastGoodC>=float(warning))
                    faultWhileHot=true;
                state=ProbeState::Fault;
                tempC=NAN;riseCps=0;previousC=NAN;previousAt=0;
                quickAnchorC=slowAnchorC=NAN; quickAnchorAt=slowAnchorAt=0;
            }
            return;
        }
        invalidStreak=0;
        if(validStreak<255)++validStreak;
        if(validStreak<3)return; // 3 successive valid samples to auto-detect
        if(state!=ProbeState::Active){
            state=ProbeState::Active;previousC=NAN;previousAt=0;
            // A repaired probe no longer has an ongoing fault. The emergency
            // is still latched separately until an explicit safe acknowledgement.
            faultWhileHot=false;
            quickAnchorC=slowAnchorC=NAN;quickAnchorAt=slowAnchorAt=0;
        }
        everActive=true;
        lastGoodC=c;
        // 5-second detection catches fast rises before absolute temperature
        // limits; a separate 30-second window detects slower sustained drift.
        // Both use elapsed millis rather than assuming samples arrive on time.
        float quick=0.0f,slow=0.0f;
        if(quickAnchorAt && uint32_t(now-quickAnchorAt)>=5000u){
            quick=(c-quickAnchorC)*1000.0f/float(uint32_t(now-quickAnchorAt));
            quickAnchorC=c;quickAnchorAt=now;
        } else if(!quickAnchorAt){quickAnchorC=c;quickAnchorAt=now?now:1;}
        if(slowAnchorAt && uint32_t(now-slowAnchorAt)>=30000u){
            slow=(c-slowAnchorC)*1000.0f/float(uint32_t(now-slowAnchorAt));
            slowAnchorC=c;slowAnchorAt=now;
        } else if(!slowAnchorAt){slowAnchorC=c;slowAnchorAt=now?now:1;}
        riseCps=quick>slow?quick:slow;
        previousC=tempC=c;previousAt=now;
        if(c>=critical){if(criticalStreak<255)++criticalStreak;}
        else criticalStreak=0;
    }
};
struct ThermalMonitor {
    ThermalProbe probes[2];
    ThermalLevel level=ThermalLevel::Offline;
    bool emergency=false;
    void update(unsigned aMv,unsigned bMv,uint32_t now,const ThermalSettings &settings) {
        if(!thermalProtectionEnabled(settings)){
            for(auto &p:probes){p=ThermalProbe{};p.state=ProbeState::Disabled;}
            level=ThermalLevel::Disabled;emergency=false;return;
        }
        probes[0].observe(aMv,now,settings.warningC,settings.criticalC,settings.sensorTypeA);
        probes[1].observe(bMv,now,settings.warningC,settings.criticalC,settings.sensorTypeB);
        bool have=false, warn=false, fault=false,critical=false;
        for(auto &p:probes) {
            // Near-zero ADC after a previously working probe may indicate
            // extreme heating OR a short. Both warrant an emergency response.
            if(p.everActive && p.lastMillivolts<75)critical=true;
            if(p.faultWhileHot)critical=true;
            if(p.state==ProbeState::Fault)fault=true;
            if(p.state!=ProbeState::Active)continue;
            have=true;
            if(p.riseCps>=settings.riseTenthsCPerSec/10.0f)
                p.riseHoldUntil=now+10000u; // prevent alarm blinking between trend windows
            if(p.tempC>=settings.warningC ||
               (p.riseHoldUntil && int32_t(p.riseHoldUntil-now)>0))warn=true;
            if(p.criticalStreak>=2)critical=true;
        }
        if(critical)emergency=true;
        level=emergency?ThermalLevel::Critical:fault?ThermalLevel::Fault:
              warn?ThermalLevel::Warning:have?ThermalLevel::Normal:ThermalLevel::Offline;
    }
};
inline const char *probeName(ProbeState state) {
    switch(state){case ProbeState::Absent:return "not_connected";case ProbeState::Active:return "active";case ProbeState::Fault:return "fault";case ProbeState::Disabled:return "disabled";}
    return "unknown";
}
inline const char *thermalLevelName(ThermalLevel level) {
    switch(level){case ThermalLevel::Offline:return "no_sensors";case ThermalLevel::Normal:return "normal";
      case ThermalLevel::Warning:return "warning";case ThermalLevel::Fault:return "sensor_fault";
      case ThermalLevel::Critical:return "critical";case ThermalLevel::Disabled:return "disabled";}
    return "unknown";
}
}

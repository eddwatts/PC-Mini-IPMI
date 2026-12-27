#pragma once
#include "ThermalProtection.h"
// Thermal protection is independent of Scarab, Wi-Fi, and Matter commands.
// Only the main loop samples ADCs or controls the motherboard optocouplers.
enum class ThermalCutoffPhase {Idle, ResetPulse, HoldingPower, AwaitOff, Finished, Failed};
ThermalCutoffPhase thermalCutoffPhase=ThermalCutoffPhase::Idle;
uint32_t thermalCutoffPhaseAt=0,thermalLastPoll=0;
bool thermalLatched=false,thermalLatchStorageFailed=false;
// Separate persisted manual lock: clearing it cannot clear a thermal alarm.
// A failed NVS read keeps the output asserted, rather than guessing unlocked.
bool manualPcLocked=false,psuTripStorageFailed=false;
bool thermalInputsOk=false;
// Rev L PCB JTRIP. The pin is a 3.3V logic signal only, not a relay coil driver.
// 10K external pull-down keeps it LOW until configured. HIGH means emergency.
static constexpr uint8_t PSU_TRIP_GPIO=10;
inline void setPsuTrip(bool cut) { digitalWrite(PSU_TRIP_GPIO,cut?HIGH:LOW); }
inline bool psuTripRequested() {
    return thermalLatched || manualPcLocked || psuTripStorageFailed;
}
inline void applyPsuTrip() {setPsuTrip(psuTripRequested());}
// Arduino-ESP32 3.x digitalWrite() silently fails before pinMode() owns the GPIO.
// Prime the ESP32-S3 output latch using its hardware registers *before*
// enabling the output driver, so a persisted lock/thermal latch is asserted
// immediately when the pad becomes an output. Then refresh via digitalWrite.
inline void initialisePsuTripOutput() {
    static_assert(PSU_TRIP_GPIO < 32, "Use the correct GPIO output bank");
    const uint32_t mask=uint32_t(1) << PSU_TRIP_GPIO;
    if(psuTripRequested()) REG_WRITE(GPIO_OUT_W1TS_REG,mask);
    else REG_WRITE(GPIO_OUT_W1TC_REG,mask);
    pinMode(PSU_TRIP_GPIO,OUTPUT);
    applyPsuTrip(); // Now Arduino owns the GPIO; works on core 3.x.
}

void loadThermalSettings() {
    Preferences prefs;
    // First boot has no ipmi-thermal namespace. Open read-write to create it
    // without touching any existing lock/latch values; READONLY would fail
    // with NVS_NOT_FOUND and incorrectly assert the PSU trip on a fresh board.
    // Other NVS open errors still fail closed below.
    if(!prefs.begin("ipmi-thermal",false)){
        psuTripStorageFailed=true; // Unknown persistent lock state: keep PSU inhibited.
        thermalInputsOk=!ipmi::thermalSettingsError(thermalConfig,pinConfig);return;
    }
    ipmi::ThermalSettings candidate;
    if(prefs.getBytesLength("settings")==sizeof(candidate) &&
       prefs.getBytes("settings",&candidate,sizeof(candidate))==sizeof(candidate) &&
       !ipmi::thermalSettingsError(candidate,pinConfig))thermalConfig=candidate;
    thermalLatched=prefs.getBool("latched",false);
    manualPcLocked=prefs.getBool("manualLock",false);
    psuTripStorageFailed=false;
    prefs.end();
    thermalInputsOk=!ipmi::thermalSettingsError(thermalConfig,pinConfig);
}
void storeThermalLatch(bool value) {
    Preferences prefs;
    if(!prefs.begin("ipmi-thermal",false)){thermalLatchStorageFailed=true;return;}
    const bool ok=prefs.putBool("latched",value)==1;
    prefs.end();
    thermalLatchStorageFailed=!ok;
}
void startThermalInputs() {
    if(!thermalInputsOk) {logEvent("Thermal ADC GPIO conflict: monitoring disabled until repaired");return;}
    analogReadResolution(12);
    const uint8_t pins[2]={thermalConfig.gpioA,thermalConfig.gpioB};
    for(unsigned i=0;i<2;++i) {
        if(!ipmi::thermalProtectionEnabled(thermalConfig) ||
           (i?thermalConfig.sensorTypeB:thermalConfig.sensorTypeA)==ipmi::THERMISTOR_DISABLED)continue;
        pinMode(pins[i],INPUT); // External 100k pull-up REQUIRED.
        analogSetPinAttenuation(pins[i],ADC_11db);
    }
}
uint32_t readThermalMillivolts(uint8_t gpio) {
    // Median suppresses spikes; 5 one-shot calibrated ADC readings per channel.
    uint32_t v[5];
    for(unsigned i=0;i<5;++i)v[i]=analogReadMilliVolts(gpio);
    for(unsigned i=1;i<5;++i){uint32_t k=v[i];unsigned j=i;while(j && v[j-1]>k){v[j]=v[j-1];--j;}v[j]=k;}
    return v[2];
}
void pollThermal(uint32_t now) {
    if(!thermalInputsOk)return;
    if(thermalLastPoll && uint32_t(now-thermalLastPoll)<ipmi::NTC_SAMPLE_INTERVAL_MS)return;
    thermalLastPoll=now?now:1;
    auto before=thermalMonitor.level;
    auto before0=thermalMonitor.probes[0].state,before1=thermalMonitor.probes[1].state;
    thermalMonitor.update(ipmi::thermalProtectionEnabled(thermalConfig) && thermalConfig.sensorTypeA!=ipmi::THERMISTOR_DISABLED
                              ?readThermalMillivolts(thermalConfig.gpioA):0,
                          ipmi::thermalProtectionEnabled(thermalConfig) && thermalConfig.sensorTypeB!=ipmi::THERMISTOR_DISABLED
                              ?readThermalMillivolts(thermalConfig.gpioB):0,now,thermalConfig);
    if(thermalMonitor.probes[0].state!=before0 || thermalMonitor.probes[1].state!=before1) {
        char line[95];snprintf(line,sizeof(line),"GPU cable sensors: A=%s B=%s",
            ipmi::probeName(thermalMonitor.probes[0].state),ipmi::probeName(thermalMonitor.probes[1].state));
        logEvent(line);
    }
    if(thermalMonitor.level!=before) {
        char line[65];snprintf(line,sizeof(line),"GPU connector protection: %s",ipmi::thermalLevelName(thermalMonitor.level));
        logEvent(line);
    }
    if(thermalMonitor.emergency && ipmi::thermalAutoShutdown(thermalConfig) && !thermalLatched) {
        thermalLatched=true;
        storeThermalLatch(true); // one NVS write per new incident; not every ADC sample
        applyPsuTrip(); // Emergency assertion never waits for a web/Matter command.
        logEvent("THERMAL SHUTDOWN LATCHED: PC restart locked");
    }
}
void pollThermalCutoff(uint32_t now) {
    if(thermalCutoffPhase==ThermalCutoffPhase::ResetPulse &&
       uint32_t(now-thermalCutoffPhaseAt)>=RESET_TAP_MS+10) {
        relaysOff(); // ensure reset is released before asserting POWER
        if(!pulseRelay(pinConfig.power,FORCE_OFF_MS)) {
            thermalCutoffPhase=ThermalCutoffPhase::Failed;
            logEvent("THERMAL ERROR: failed to hold POWER after reset");return;
        }
        thermalCutoffPhase=ThermalCutoffPhase::HoldingPower;
        thermalCutoffPhaseAt=now;
        activeActionKind=ActionKind::ForceOff;
        logEvent("THERMAL: RESET released; POWER held 6 seconds");
    }
    if(thermalCutoffPhase==ThermalCutoffPhase::HoldingPower &&
       uint32_t(now-thermalCutoffPhaseAt)>=FORCE_OFF_MS+100) {
        thermalCutoffPhase=ThermalCutoffPhase::AwaitOff;
        thermalCutoffPhaseAt=now;
    }
    if(thermalCutoffPhase==ThermalCutoffPhase::AwaitOff &&
       uint32_t(now-thermalCutoffPhaseAt)>=PLED_STABLE_MS+1500) {
        const bool off=hardwareState(now)==ipmi::PowerState::Off;
        thermalCutoffPhase=off?ThermalCutoffPhase::Finished:ThermalCutoffPhase::Failed;
        logEvent(off?"THERMAL: PLED confirms PC off":"THERMAL WARNING: PC off not confirmed; inspect immediately");
    }
    if(!ipmi::thermalProtectionEnabled(thermalConfig) || !ipmi::thermalAutoShutdown(thermalConfig) || !ENABLE_POWER_CONTROL || !ENABLE_PLED ||
       !thermalLatched || !thermalMonitor.emergency || setupActive || !releaseTimer ||
       thermalCutoffPhase!=ThermalCutoffPhase::Idle || otaBusy)return;
    // Never blindly toggle POWER when off/unknown. Require proven PLED ON.
    if(hardwareState(now)!=ipmi::PowerState::On)return;
    // Safety action preempts an ordinary queued power/reset pulse.
    relaysOff();
    // Cut PSU demand immediately alongside the RESET pulse, if a compatible
    // active-HIGH external trip module is connected. Latch HIGH until acknowledged.
    applyPsuTrip();
    if(!pulseRelay(pinConfig.reset,RESET_TAP_MS)) {
        thermalCutoffPhase=ThermalCutoffPhase::Failed;
        logEvent("THERMAL ERROR: cannot pulse RESET");return;
    }
    thermalCutoffPhase=ThermalCutoffPhase::ResetPulse;
    thermalCutoffPhaseAt=now;
    activeActionKind=ActionKind::Reset;
    haveAction=true;lastAction=now;
    logEvent("THERMAL EMERGENCY: RESET pulse then 6-second POWER hold");
}
inline bool thermalSafeToClear(uint32_t now) {
    if(hardwareState(now)!=ipmi::PowerState::Off || relayActive ||
       thermalCutoffPhase==ThermalCutoffPhase::ResetPulse ||
       thermalCutoffPhase==ThermalCutoffPhase::HoldingPower)return false;
    bool valid=false;
    for(const auto &p:thermalMonitor.probes) {
        if(p.state==ipmi::ProbeState::Fault)return false;
        if(p.state==ipmi::ProbeState::Active) {
            valid=true;if(p.tempC>float(thermalConfig.warningC)-5.0f)return false;
        }
    }
    return valid;
}

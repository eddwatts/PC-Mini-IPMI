#pragma once
#include "HardwareStatus.h"
// No writes, no new ADC conversions, no extra timers or background tasks.
// The controller's existing sample caches provide duty cycle and thermistors.
void sendHardwareStatus() {
    if(!authorised())return;
    const uint32_t inLow=REG_READ(GPIO_IN_REG),inHigh=REG_READ(GPIO_IN1_REG);
    const uint32_t outLow=REG_READ(GPIO_OUT_REG),outHigh=REG_READ(GPIO_OUT1_REG);
    const auto power=ipmi::sampledSignal(pinConfig.power,true,outLow,outHigh);
    const auto reset=ipmi::sampledSignal(pinConfig.reset,true,outLow,outHigh);
    const auto caseLed=ipmi::sampledSignal(pinConfig.casePled,pinConfig.casePled!=0,outLow,outHigh);
    const auto trip=ipmi::sampledSignal(PSU_TRIP_GPIO,true,outLow,outHigh);
    const auto pled=ipmi::sampledSignal(pinConfig.pled,ENABLE_PLED,inLow,inHigh);
    const auto hdd=ipmi::sampledSignal(pinConfig.hdd,ENABLE_HDD_LED && hddRunning,inLow,inHigh);
    const auto button=ipmi::sampledSignal(pinConfig.casePower,casePowerInputReady,inLow,inHigh);
    const auto activity=hddSnapshot();
    const auto pixel=ipmi::commandedPixel(pinConfig.rgb,previousFeedback,previousLedBrightness);
    const auto ext=ipmi::commandedPixel(pinConfig.externalRgb,previousFeedback,previousLedBrightness);
    char duty[16]="null",pulses[16]="null";
    if(activity.valid) {
        snprintf(duty,sizeof(duty),"%.1f",double(activity.percent));
        snprintf(pulses,sizeof(pulses),"%lu",static_cast<unsigned long>(activity.pulses));
    }
    char temps[2][16],mv[2][16];const char *probeStates[2];
    for(unsigned i=0;i<2;++i) {
        const auto &p=thermalMonitor.probes[i];
        const bool configured=ipmi::thermalProtectionEnabled(thermalConfig) &&
            (i?thermalConfig.sensorTypeB:thermalConfig.sensorTypeA)!=ipmi::THERMISTOR_DISABLED;
        const bool active=configured && thermalInputsOk && p.state==ipmi::ProbeState::Active && isfinite(p.tempC);
        probeStates[i]=!configured?"disabled":!thermalInputsOk?"conflict":ipmi::probeName(p.state);
        if(active)snprintf(temps[i],sizeof(temps[i]),"%.1f",double(p.tempC));else strcpy(temps[i],"null");
        // A missing initial sample is not a measured zero.
        if(configured && thermalInputsOk && (p.validStreak || p.invalidStreak || p.everActive))
            snprintf(mv[i],sizeof(mv[i]),"%u",unsigned(p.lastMillivolts));
        else strcpy(mv[i],"null");
    }
    char buf[1280];
    const int n=snprintf(buf,sizeof(buf),
        "{\"profile\":%u,\"power\":[%u,%s],\"reset\":[%u,%s],\"case_led\":[%u,%s],\"trip\":[%u,%s],"
        "\"pled\":[%u,%s,%s,%s],\"hdd\":[%u,%s,%s,%s,%s],"
        "\"case_button\":[%u,%s,%s,%s,%s],"
        "\"rgb\":[%u,%s,%u,%u,%u,%u],\"external_rgb\":[%u,%s,%u,%u,%u,%u],"
        "\"thermistors\":[[%u,\"%s\",%s,%s],[%u,\"%s\",%s,%s]],"
        "\"remote_enabled\":%s,\"trip_requested\":%s}",
        unsigned(pinConfig.profile),unsigned(power.gpio),ipmi::levelJson(power.level),
        unsigned(reset.gpio),ipmi::levelJson(reset.level),unsigned(caseLed.gpio),ipmi::levelJson(caseLed.level),
        unsigned(trip.gpio),ipmi::levelJson(trip.level),
        unsigned(pled.gpio),ipmi::levelJson(pled.level),ipmi::activeJson(pled,PLED_ACTIVE_LOW),
        ENABLE_PLED?ipmi::boolJson(pledStable):"null",
        unsigned(hdd.gpio),ipmi::levelJson(hdd.level),ipmi::activeJson(hdd,HDD_LED_ACTIVE_LOW),duty,pulses,
        unsigned(button.gpio),ipmi::levelJson(button.level),ipmi::activeJson(button,true),
        casePowerInputReady?ipmi::boolJson(casePowerButton.pressed()):"null",
        casePowerInputReady?ipmi::boolJson(casePowerButton.forwarding()):"null",
        unsigned(pixel.gpio),ipmi::boolJson(pixel.known),unsigned(pixel.red),unsigned(pixel.green),unsigned(pixel.blue),unsigned(pixel.brightness),
        unsigned(ext.gpio),ipmi::boolJson(ext.known),unsigned(ext.red),unsigned(ext.green),unsigned(ext.blue),unsigned(ext.brightness),
        unsigned(thermalConfig.gpioA),probeStates[0],temps[0],mv[0],unsigned(thermalConfig.gpioB),probeStates[1],temps[1],mv[1],
        ipmi::boolJson(ENABLE_POWER_CONTROL && !setupActive),ipmi::boolJson(psuTripRequested()));
    if(n<=0 || size_t(n)>=sizeof(buf)){apiError(500,"Hardware status unavailable");return;}
    server.send(200,"application/json",buf);
}

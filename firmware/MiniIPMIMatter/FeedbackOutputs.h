#pragma once
#include "IdentifyPolicy.h"
#include "GpuFaultMorse.h"
#include "CasePledIndicator.h"
// One colour and one power-state brightness feed both LEDs; pins/order may differ.
// Pin settings are immutable for this boot. GPIO work stays in setup()/loop().
extern bool thermalLatched; // Persisted thermal shutdown reason (ThermalRuntime.h).
uint32_t previousFeedback=0xffffffff;
uint8_t previousLedBrightness=255;
uint32_t gpuFaultMorseStartedAt=0;
bool gpuFaultMorseRunning=false;
bool previousCaseLedOn=false;
void writeFeedbackPixel(uint8_t pin,uint8_t brightness,uint8_t order,ipmi::FeedbackColor c) {
    const uint8_t r=uint16_t(c.r)*brightness/255;
    const uint8_t g=uint16_t(c.g)*brightness/255;
    const uint8_t b=uint16_t(c.b)*brightness/255;
    rgbLedWriteOrdered(pin,order?LED_COLOR_ORDER_RGB:LED_COLOR_ORDER_GRB,r,g,b);
}
void pollFeedback(uint32_t now) {
    const auto status=currentFeedback(now);
    // Only signal the specific cause once an automatic GPU thermal shutdown
    // is latched AND the motherboard PLED confirms power is off. Keep the
    // urgent normal red alarm while the reset/power-off action is in progress.
    // Because the thermal latch persists in NVS, Morse resumes after reboot.
    const bool gpuShutdownOff=thermalLatched &&
        status.state==ipmi::FeedbackState::ThermalCritical &&
        hardwareState(now)==ipmi::PowerState::Off;
    if(gpuShutdownOff && !gpuFaultMorseRunning)gpuFaultMorseStartedAt=now;
    gpuFaultMorseRunning=gpuShutdownOff;
    // The ordinary 2-wire case PLED normally follows the motherboard optocoupler
    // input (including sleep blinking); after a confirmed GPU shutdown it flashes
    // the same Morse pattern as the WS2812 LEDs. Never feed PLED voltage directly
    // into this output -- use a separate series resistor and transistor driver.
    if(pinConfig.casePled) {
        const bool lit=ipmi::ordinaryCaseLedOn(ENABLE_PLED,pledRaw,gpuShutdownOff,
                            uint32_t(now-gpuFaultMorseStartedAt));
        if(lit!=previousCaseLedOn){digitalWrite(pinConfig.casePled,lit?HIGH:LOW);previousCaseLedOn=lit;}
    }
    const bool identifying=ipmi::identifyingAt(ipmi::identifyUntilMs.load(std::memory_order_relaxed),now) &&
                           ipmi::identifyCanOverlay(status.state);
    const auto c=gpuShutdownOff
        ?(ipmi::gpuFaultMorseOn(uint32_t(now-gpuFaultMorseStartedAt))
            ?ipmi::FeedbackColor{255,0,0}:ipmi::FeedbackColor{0,0,0})
        :identifying?ipmi::identifyBlink(now):ipmi::displayedColor(status,now);
    const uint32_t packed=uint32_t(c.r)<<16|uint32_t(c.g)<<8|c.b;
    // Dim only when PLED confirms OFF AND PC telemetry is stale.
    // Deliberate Identify uses configured PC-on brightness even if the PC is
    // off; the normal power-state brightness is restored as soon as it ends.
    // GPU FAULT Morse uses PC-on brightness so it remains visible while off.
    const uint8_t sharedBrightness=!identifying &&
        status.state!=ipmi::FeedbackState::ThermalCritical &&
        status.state!=ipmi::FeedbackState::ThermalWarning &&
        status.state!=ipmi::FeedbackState::ThermalFault &&
        ipmi::caseLedUsesOffBrightness(
        hardwareState(now),telemetry.fresh(now,TELEMETRY_TIMEOUT_MS))
        ?pinConfig.externalOffBrightness:pinConfig.externalBrightness;
    if(packed==previousFeedback && sharedBrightness==previousLedBrightness)return;
    writeFeedbackPixel(pinConfig.rgb,sharedBrightness,pinConfig.rgbOrder,c);
    writeFeedbackPixel(pinConfig.externalRgb,sharedBrightness,pinConfig.externalRgbOrder,c);
    previousFeedback=packed;
    previousLedBrightness=sharedBrightness;
}
void clearFeedback() {
    // Clear the currently configured pins before a settings restart, preventing
    // old pixels retaining a latched colour when their pin mapping changes.
    const ipmi::FeedbackColor off={0,0,0};
    writeFeedbackPixel(pinConfig.rgb,0,pinConfig.rgbOrder,off);
    writeFeedbackPixel(pinConfig.externalRgb,0,pinConfig.externalRgbOrder,off);
    previousFeedback=0xffffffff;
    previousLedBrightness=255;
    gpuFaultMorseRunning=false;
    if(pinConfig.casePled) digitalWrite(pinConfig.casePled,LOW);
    previousCaseLedOn=false;
}

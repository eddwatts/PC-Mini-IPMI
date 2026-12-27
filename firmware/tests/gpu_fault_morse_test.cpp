#include <cassert>
#include <cstdio>
#include <vector>
#include <atomic>
#include "../MiniIPMIMatter/PinSettings.h"
#include "../MiniIPMIMatter/FeedbackPolicy.h"
#include "../MiniIPMIMatter/Telemetry.h"
#include "../MiniIPMIMatter/GpuFaultMorse.h"
using namespace ipmi;

// Verify literal Morse timing for GPU FAULT, including word gaps and repeats.
static bool at(unsigned units) {return gpuFaultMorseOn(units*GPU_FAULT_DOT_MS);}
struct Frame {uint8_t pin, r,g,b;};
std::vector<Frame> frames;
Telemetry telemetry;
constexpr uint32_t TELEMETRY_TIMEOUT_MS=5000;
PinSettings pinConfig;
PowerState powerState=PowerState::On;
bool thermalLatched=false;
PowerState hardwareState(uint32_t) {return powerState;}
FeedbackStatus currentFeedback(uint32_t) {
    return thermalLatched?FeedbackStatus{FeedbackState::ThermalCritical,{255,0,0},true}
                         :FeedbackStatus{FeedbackState::UnlitNoTelemetry,{0,0,255},false};
}
enum {LED_COLOR_ORDER_GRB=0,LED_COLOR_ORDER_RGB=1};
void rgbLedWriteOrdered(uint8_t pin,int,uint8_t r,uint8_t g,uint8_t b) {
    frames.push_back({pin,r,g,b});
}
constexpr bool ENABLE_PLED=true;
bool pledRaw=false;
enum {HIGH=1,LOW=0};
std::vector<std::pair<uint8_t,int>> mono;
void digitalWrite(uint8_t pin,int level){mono.push_back({pin,level});}
#include "../MiniIPMIMatter/FeedbackOutputs.h"
void expectRed(bool on) {
    assert(frames.size()==2);
    assert(frames[0].pin==pinConfig.rgb && frames[1].pin==pinConfig.externalRgb);
    for(auto &frame:frames) {
        assert(frame.g==0 && frame.b==0);
        assert(frame.r==(on?pinConfig.externalBrightness:0));
    }
    frames.clear();
}
int main() {
    // G (--.) begins with two dashes, then one dot, then letter silence.
    assert(at(0) && at(2) && !at(3) && at(4) && !at(7) && at(8) && !at(9));
    // P (.--.) starts after the three-unit letter gap following G.
    assert(!at(11) && at(12) && !at(13) && at(14));
    // '/' between GPU and FAULT is a seven-unit silence.
    assert(!at(33) && !at(39) && at(40));
    // Last T dash, final 7 units silence and repeat.
    assert(at(82) && !at(85) && !at(91) && at(92));
    assert(gpuFaultMorseOn(0xffffffffU)==at((0xffffffffU/GPU_FAULT_DOT_MS)%GPU_FAULT_CYCLE_UNITS));
    pinConfig.externalBrightness=40;pinConfig.externalOffBrightness=2;
    pinConfig.casePled=9;
    pledRaw=true;
    // Prior to shutdown, urgent alarm stays standard red (no Morse).
    thermalLatched=true;powerState=PowerState::On;
    pollFeedback(1000);expectRed(true);
    assert(mono.size()==1 && mono.back().first==9 && mono.back().second==HIGH);
    pollFeedback(1150);assert(frames.empty());
    // Once PLED confirms OFF, both outputs start MORSE from G (a dash).
    powerState=PowerState::Off;
    pollFeedback(2000);assert(frames.empty()); // Same red colour, no duplicate write needed.
    assert(gpuFaultMorseRunning && gpuFaultMorseStartedAt==2000);
    pollFeedback(2000+3*GPU_FAULT_DOT_MS);expectRed(false);
    assert(mono.back().second==LOW);
    pollFeedback(2000+4*GPU_FAULT_DOT_MS);expectRed(true);
    assert(mono.back().second==HIGH);
    // Identify cannot suppress the thermal Morse, including the OFF phase.
    identifyUntilMs.store(identifyDeadline(true,true,4000));
    pollFeedback(2000+9*GPU_FAULT_DOT_MS);expectRed(false);
    // Reboot while still latched: reset the animation and start again.
    gpuFaultMorseRunning=false;previousFeedback=0xffffffff;
    pollFeedback(5500);expectRed(true);
    assert(gpuFaultMorseStartedAt==5500);
    // Acknowledgement returns to normal, dim PC-off blue.
    thermalLatched=false;pledRaw=false;identifyUntilMs.store(0);
    pollFeedback(5501);
    assert(frames.size()==2 && frames[0].b==2 && frames[1].b==2);
    assert(!gpuFaultMorseRunning && mono.back().second==LOW);
    puts("PASS: GPU FAULT Morse timing, both LEDs, brightness, reboot and alarm acknowledgement");
}

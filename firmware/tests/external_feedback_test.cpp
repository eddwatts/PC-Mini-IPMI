#include <cassert>
#include <cstdio>
#include <vector>
#include <atomic>
#include "../MiniIPMIMatter/PinSettings.h"
#include "../MiniIPMIMatter/FeedbackPolicy.h"
#include "../MiniIPMIMatter/Telemetry.h"
ipmi::Telemetry telemetry;
bool thermalLatched=false;
constexpr uint32_t TELEMETRY_TIMEOUT_MS=5000;
ipmi::PinSettings pinConfig;
ipmi::PowerState powerState=ipmi::PowerState::On;
ipmi::PowerState hardwareState(uint32_t){return powerState;}
ipmi::FeedbackStatus status={ipmi::FeedbackState::Telemetry,{0,255,0},false};
ipmi::FeedbackStatus currentFeedback(uint32_t){return status;}
enum {LED_COLOR_ORDER_GRB=0,LED_COLOR_ORDER_RGB=1};
struct Frame {uint8_t pin;int order;uint8_t r,g,b;};
std::vector<Frame> frames;
void rgbLedWriteOrdered(uint8_t pin,int order,uint8_t r,uint8_t g,uint8_t b){frames.push_back({pin,order,r,g,b});}
constexpr bool ENABLE_PLED=true;
bool pledRaw=false;
enum {HIGH=1,LOW=0};
std::vector<std::pair<uint8_t,int>> mono;
void digitalWrite(uint8_t pin,int level){mono.push_back({pin,level});}
#include "../MiniIPMIMatter/FeedbackOutputs.h"
void reset(){
 ipmi::identifyUntilMs.store(0);pinConfig=ipmi::PinSettings{};
 previousFeedback=0xffffffff;previousLedBrightness=255;
 gpuFaultMorseRunning=false;gpuFaultMorseStartedAt=0;thermalLatched=false;
 powerState=ipmi::PowerState::On;telemetry=ipmi::Telemetry{};
 status={ipmi::FeedbackState::Telemetry,{0,255,0},false};frames.clear();mono.clear();previousCaseLedOn=false;
}
void both(uint8_t level, char colour){
 assert(frames.size()==2&&frames[0].pin==21&&frames[1].pin==8);
 auto val=[&](const Frame &f){return colour=='g'?f.g:colour=='b'?f.b:f.r;};
 assert(val(frames[0])==level&&val(frames[1])==level);
}
int main(){
 // Ordinary two-wire case LED repeats the PLED optocoupler even when the
 // RGB status has not changed; its LED driver is active-high transistor.
 reset();pinConfig.casePled=9;pledRaw=true;pollFeedback(0);
 assert(mono.size()==1 && mono.back().first==9 && mono.back().second==HIGH);
 frames.clear();pledRaw=false;pollFeedback(50);
 assert(mono.size()==2 && mono.back().second==LOW && frames.empty());
 pledRaw=true;pollFeedback(100);assert(mono.size()==3 && mono.back().second==HIGH);
 reset();pollFeedback(0);both(16,'g');frames.clear();pollFeedback(50);assert(frames.empty());
 // Both outputs are driven even when the saved legacy enable flags say off.
 reset();pinConfig.rgbEnabled=0;pinConfig.externalRgbEnabled=0;pollFeedback(0);both(16,'g');
 // Preserve independent RGB/GRB ordering.
 reset();pinConfig.externalRgbOrder=1;pinConfig.externalBrightness=32;pollFeedback(0);both(32,'g');
 assert(frames[0].order==LED_COLOR_ORDER_GRB&&frames[1].order==LED_COLOR_ORDER_RGB);
 // Blinking status is synchronized on both outputs.
 reset();status={ipmi::FeedbackState::Connecting,{0,0,255},true};pollFeedback(100);both(16,'b');
 frames.clear();pollFeedback(300);both(0,'b');frames.clear();pollFeedback(500);assert(frames.empty());
 pollFeedback(1000);both(16,'b');
 // Shared off brightness, including refreshing an unchanged status colour.
 reset();pinConfig.externalBrightness=42;pinConfig.externalOffBrightness=2;pollFeedback(0);both(42,'g');
 frames.clear();powerState=ipmi::PowerState::Off;pollFeedback(100);both(2,'g');
 frames.clear();pollFeedback(200);assert(frames.empty());
 powerState=ipmi::PowerState::On;pollFeedback(300);both(42,'g');
 // Fresh Scarab telemetry prevents dimming if the PLED input reports off.
 reset();pinConfig.externalBrightness=42;pinConfig.externalOffBrightness=2;
 powerState=ipmi::PowerState::Off;telemetry.received=true;telemetry.lastUpdate=100;
 pollFeedback(100);both(42,'g');frames.clear();pollFeedback(4999);assert(frames.empty());
 pollFeedback(5100);both(2,'g');frames.clear();telemetry.lastUpdate=5101;pollFeedback(5101);both(42,'g');
 frames.clear();powerState=ipmi::PowerState::Unknown;telemetry.received=false;pollFeedback(5200);assert(frames.empty());
 powerState=ipmi::PowerState::Off;pollFeedback(5300);both(2,'g');
 // Zero brightness disables light output while continuing to send data to both LEDs.
 reset();pinConfig.externalBrightness=0;pollFeedback(0);both(0,'g');
 // Identify uses the shared on-level and restores the shared off-level.
 reset();pinConfig.externalBrightness=32;pinConfig.externalOffBrightness=2;
 powerState=ipmi::PowerState::Off;status={ipmi::FeedbackState::UnlitNoTelemetry,{0,0,255},false};
 ipmi::identifyUntilMs.store(ipmi::identifyDeadline(true,true,0));
 pollFeedback(0);both(32,'r');frames.clear();pollFeedback(250);both(0,'r');
 frames.clear();pollFeedback(500);both(32,'r');frames.clear();pollFeedback(5000);both(2,'b');
 ipmi::identifyUntilMs.store(ipmi::identifyDeadline(true,false,6000));
 status={ipmi::FeedbackState::Action,{255,0,0},false};frames.clear();pollFeedback(6000);both(2,'r');
 // Normal state restores after an Identify cancellation.
 status={ipmi::FeedbackState::Telemetry,{0,255,0},false};powerState=ipmi::PowerState::On;
 frames.clear();ipmi::identifyUntilMs.store(0);pollFeedback(6250);both(32,'g');
 frames.clear();clearFeedback();both(0,'r');frames.clear();pollFeedback(6250);both(32,'g');
 puts("PASS: both always-on pixels, shared on/off brightness, PLED/telemetry, Identify, order, blink and clear");
}

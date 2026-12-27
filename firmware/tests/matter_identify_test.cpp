#include <cassert>
#include <cstdio>
#include <initializer_list>
#include "../MiniIPMIMatter/IdentifyPolicy.h"
using namespace ipmi;
static bool equal(FeedbackColor a,FeedbackColor b) {return a.r==b.r&&a.g==b.g&&a.b==b.b;}
int main() {
 assert(identifyDeadline(false,false,12)==0);
 auto effect=identifyDeadline(true,true,100);
 assert(effect==5100 && identifyingAt(effect,100) && identifyingAt(effect,5099));
 assert(!identifyingAt(effect,5100) && !identifyingAt(effect,5200));
 auto timed=identifyDeadline(true,false,900);
 assert(timed==60900 && identifyingAt(timed,60900-1) && !identifyingAt(timed,60900));
 // Trigger effect expiry even when no STOP callback follows.
 assert(equal(identifyBlink(0),{255,255,255}));
 assert(equal(identifyBlink(249),{255,255,255}));
 assert(equal(identifyBlink(250),{0,0,0}));
 assert(equal(identifyBlink(500),{255,255,255}));
 for(auto state:{FeedbackState::Updating,FeedbackState::Action,FeedbackState::Setup,FeedbackState::Connecting})
    assert(!identifyCanOverlay(state));
 for(auto state:{FeedbackState::Pairing,FeedbackState::Telemetry,FeedbackState::PoweredNoTelemetry,
                FeedbackState::UnlitNoTelemetry,FeedbackState::Uncertain})assert(identifyCanOverlay(state));
 // millis() rolls over, but short intervals still expire in the right order.
 const uint32_t start=0xfffffff0U;
 auto wrap=identifyDeadline(true,true,start);
 assert(identifyingAt(wrap,start) && identifyingAt(wrap,0x00000015U));
 assert(!identifyingAt(wrap,wrap));
 // Zero remains the disabled marker even if an exact deadline wraps there.
 assert(identifyDeadline(true,true,0xffffec78U)!=0);
 puts("PASS: Matter Identify deadline, stop, timeout, rollover, flash phase and safety priority");
}

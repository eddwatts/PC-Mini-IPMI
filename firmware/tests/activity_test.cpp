#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>
#include "../MiniIPMIMatter/DutyCycle.h"
#include "../MiniIPMIMatter/PowerPolicy.h"
using namespace ipmi;
void pct(DutySample s,float expected,uint32_t pulses,uint32_t duration=1000000) {
    assert(s.valid && std::fabs(s.percent-expected)<0.001f);
    assert(s.pulses==pulses && s.windowUs==duration);
}
int main() {
    DutyCycle d;d.begin(false,0);pct(d.sample(1000000),0,0);
    d.begin(true,0);pct(d.sample(1000000),100,0);pct(d.sample(2000000),100,0);
    d.begin(false,0);d.edge(true,250000);d.edge(false,500000);pct(d.sample(1000000),25,1);
    d.begin(false,0);d.edge(true,900000);pct(d.sample(1000000),10,1);
    d.edge(false,1100000);pct(d.sample(2000000),10,0);
    d.begin(false,0);d.edge(true,1000);d.edge(false,1100);d.edge(true,2000);d.edge(false,2100);
    pct(d.sample(1000000),0.02f,2);
    d.begin(true,UINT64_C(0x100000000));pct(d.sample(UINT64_C(0x100000000)+1500000),100,0,1500000);
    d.begin(false,5);assert(!d.sample(5).valid);
    assert(powerDecision("on",PowerState::Off,false,false,true)==PowerDecision::Disabled);
    assert(powerDecision("on",PowerState::On,false,false,true)==PowerDecision::Disabled);
    for(auto s:{PowerState::Unknown,PowerState::Transition,PowerState::Blinking})
        assert(powerDecision("on",s,true,false,true)==PowerDecision::Unstable);
    assert(powerDecision("on",PowerState::On,true,false,true)==PowerDecision::NoChange);
    assert(powerDecision("shutdown",PowerState::Off,true,true,true)==PowerDecision::NoChange);
    assert(powerDecision("on",PowerState::Off,true,true,true)==PowerDecision::Busy);
    assert(powerDecision("on",PowerState::Off,true,false,true)==PowerDecision::Pulse);
    assert(powerDecision("shutdown",PowerState::On,true,false,true)==PowerDecision::Pulse);
    assert(powerDecision("on",PowerState::On,true,false,false)==PowerDecision::Mismatch);
    puts("Activity and shared power checks passed");
}

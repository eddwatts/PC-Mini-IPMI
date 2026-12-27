#include <cassert>
#include <cstdio>
#include <initializer_list>
#include "../MiniIPMIMatter/FeedbackPolicy.h"
using namespace ipmi;
bool eq(FeedbackColor a,FeedbackColor b){return a.r==b.r && a.g==b.g && a.b==b.b;}
int main() {
    auto status=feedbackStatus(false,false,false,true,true,true,true,false,PowerState::Off);
    assert(status.state==FeedbackState::Telemetry && eq(status.color,{0,255,0}));
    // Fresh data remains green even with an unwired PLED pull-up.
    status=feedbackStatus(false,false,false,true,true,true,false,false,PowerState::On);
    assert(status.state==FeedbackState::PoweredNoTelemetry && eq(status.color,{255,100,0}));
    status=feedbackStatus(false,false,false,true,true,true,false,false,PowerState::Off);
    assert(status.state==FeedbackState::UnlitNoTelemetry && eq(status.color,{0,0,255}) && !status.blink);
    for(auto state:{PowerState::Unknown,PowerState::Blinking,PowerState::Transition}) {
        status=feedbackStatus(false,false,false,true,true,true,false,false,state);
        assert(status.state==FeedbackState::Uncertain && eq(status.color,{180,0,255}));
    }
    status=feedbackStatus(false,false,false,false,true,true,true,false,PowerState::On);
    assert(status.state==FeedbackState::Connecting && status.blink);
    assert(eq(displayedColor(status,0),status.color));assert(eq(displayedColor(status,500),{0,0,0}));
    // Matter publishes the base colour, not the local blink's OFF phase.
    assert(eq(status.color,{0,0,255}));
    status=feedbackStatus(false,false,false,true,true,false,true,false,PowerState::On);
    assert(status.state==FeedbackState::Pairing && status.blink);
    status=feedbackStatus(false,false,false,true,true,true,true,true,PowerState::On);
    assert(status.state==FeedbackState::Setup && eq(status.color,{255,255,255}));
    status=feedbackStatus(false,false,true,false,true,false,true,true,PowerState::Off);
    assert(status.state==FeedbackState::Action && eq(status.color,{255,0,0}));
    status=feedbackStatus(true,false,true,false,true,false,true,true,PowerState::Off);
    assert(status.state==FeedbackState::Updating && eq(status.color,{0,255,255}));
    assert(recentAction(true,1000,900));assert(!recentAction(false,1000,900));
    assert(!recentAction(true,4000,1000));assert(recentAction(true,20,0xfffffff0));
    assert(!statusLightWriteAllowed(false) && statusLightWriteAllowed(true));
    puts("PASS: shared status colours, fresh-data precedence, blink/base distinction, transient actions, rollover and info-only publication policy");
}

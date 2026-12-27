#include <cassert>
#include <cstdio>
#include <cstring>
#include "../MiniIPMIMatter/StatusColours.h"
using namespace ipmi;
bool eq(FeedbackColor a, FeedbackColor b){return a.r==b.r&&a.g==b.g&&a.b==b.b;}
int main(){
    StatusColours settings;
    const FeedbackColor expected[]={ {0,255,255},{255,0,0},{255,255,255},{0,0,255},{180,0,255},{0,255,0},{255,100,0},{0,0,255},{180,0,255} };
    for(unsigned i=0;i<STATUS_COUNT;++i){
        auto state=static_cast<FeedbackState>(i);
        assert(eq(configuredColour(state,settings),expected[i]));
        auto original=feedbackStatus(false,false,false,true,true,true,true,false,PowerState::Off);
        original.state=state;original.blink=(i==3 || i==4 || i==2);
        auto painted=applyStatusColours(original,settings);
        assert(painted.state==state&&painted.blink==original.blink&&eq(painted.color,expected[i]));
    }
    settings.choices[5]=13;settings.choices[6]=5;
    assert(validStatusColours(settings));
    auto live=applyStatusColours(feedbackStatus(false,false,false,true,true,true,true,false,PowerState::On),settings);
    assert(live.state==FeedbackState::Telemetry&&eq(live.color,{255,0,150}));
    auto notFresh=applyStatusColours(feedbackStatus(false,false,false,true,true,true,false,false,PowerState::On),settings);
    assert(notFresh.state==FeedbackState::PoweredNoTelemetry&&eq(notFresh.color,{0,255,0}));
    StatusColours saved;assert(decodeStatusColours(&settings,sizeof(settings),saved));assert(saved.choices[5]==13);
    assert(!decodeStatusColours(&settings,sizeof(settings)-1,saved));
    settings.choices[1]=STATUS_PALETTE_COUNT;assert(!validStatusColours(settings));assert(!decodeStatusColours(&settings,sizeof(settings),saved));
    settings=StatusColours{};settings.reserved[2]=1;assert(!validStatusColours(settings));
    assert(!decodeStatusColours(nullptr,sizeof(settings),saved));
    puts("PASS: nine default colours, individually customisable statuses, shared blink/priority, record validation and upgrade defaults");
}

#include <cassert>
#include <cstdio>
#include <cmath>
#include <initializer_list>
#include "../MiniIPMIMatter/MatterPolicy.h"
using namespace ipmi;
int main() {
    assert(!strcmp(matterQueueError(1,true,false,false,PowerState::Off,0,250),"refused: power control locked"));
    assert(!strcmp(matterQueueError(1,true,true,true,PowerState::Off,0,250),"refused: action, cooldown or maintenance"));
    assert(!strcmp(matterQueueError(1,true,true,false,PowerState::Unknown,0,250),"refused: PLED state uncertain"));
    assert(!strcmp(matterQueueError(1,true,true,false,PowerState::Off,251,250),"refused: sensed state too old"));
    assert(matterQueueError(2,true,true,false,PowerState::Off,0,250));
    assert(!matterQueueError(3,false,false,true,PowerState::Unknown,1000,250));

    assert(!strcmp(matterAction(1,true),"on"));
    assert(!strcmp(matterAction(1,false),"shutdown"));
    assert(!strcmp(matterAction(2,true),"reset"));
    assert(!strcmp(matterAction(3,true),"forceoff"));
    assert(!matterAction(2,false) && !matterAction(3,false) && !matterAction(4,true));
    for(unsigned id:{1U,2U,3U}) {
        assert(!matterMayQueue(id,true,false,false,PowerState::On,0,250));
        assert(!matterMayQueue(id,true,true,false,PowerState::On,251,250));
        for(auto power:{PowerState::Unknown,PowerState::Blinking,PowerState::Transition})
            assert(!matterMayQueue(id,true,true,false,power,0,250));
    }
    for(unsigned id:{2U,3U}) {
        assert(!matterMayQueue(id,true,true,true,PowerState::On,0,250));
        assert(!matterMayQueue(id,true,true,false,PowerState::Off,0,250));
        assert(matterMayQueue(id,true,true,false,PowerState::On,0,250));
        assert(matterMayQueue(id,false,false,true,PowerState::Unknown,9999,250));
    }
    assert(matterMayQueue(1,true,true,false,PowerState::Off,0,250));
    assert(matterMayQueue(1,true,true,true,PowerState::On,0,250));
    assert(!matterMayQueue(1,true,true,true,PowerState::Off,0,250));
    int16_t raw=0;
    assert(matterTemperature(52.25f,true,raw) && raw==5225);
    assert(matterTemperature(0,true,raw) && raw==0);
    assert(!matterTemperature(52.25f,false,raw));
    assert(!matterTemperature(-1,true,raw));
    assert(!matterTemperature(NAN,true,raw));
    assert(!matterTemperature(INFINITY,true,raw));
    assert(!matterTemperature(400,true,raw));
    puts("PASS: Matter command mapping, locks, cooldown, stale gate, recovery OFF and missing temperature");
}

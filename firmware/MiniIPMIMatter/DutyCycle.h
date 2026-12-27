#pragma once
#include <stdint.h>
#ifdef ESP32
#include <esp_attr.h>
#define IPMI_DUTY_ISR IRAM_ATTR
#else
#define IPMI_DUTY_ISR
#endif
namespace ipmi {
struct DutySample {
    float percent=0;
    uint32_t pulses=0;
    uint32_t windowUs=0;
    bool valid=false;
};
// Access only while holding the shared GPIO/timer critical-section lock.
// Integrates time in the lit state, including a light held continuously on.
class DutyCycle {
    bool lit=false;
    uint64_t last=0,start=0,onTime=0;
    uint32_t pulses=0;
    void IPMI_DUTY_ISR account(uint64_t now) {if(lit)onTime+=now-last;last=now;}
public:
    void begin(bool initiallyLit,uint64_t now) {lit=initiallyLit;last=start=now;onTime=0;pulses=0;}
    void IPMI_DUTY_ISR edge(bool next,uint64_t now) {
        account(now);
        if(next && !lit) ++pulses;
        lit=next;
    }
    DutySample sample(uint64_t now) {
        account(now);uint64_t elapsed=now-start;
        DutySample result;
        if(elapsed && elapsed<=UINT32_MAX) {
            result.percent=float(double(onTime)*100.0/double(elapsed));
            result.pulses=pulses;result.windowUs=uint32_t(elapsed);result.valid=true;
        }
        start=now;onTime=0;pulses=0;return result;
    }
};
}

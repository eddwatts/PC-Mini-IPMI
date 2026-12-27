#pragma once
#include <stdint.h>

namespace ipmi {
// Latching GPU thermal shutdown is signalled by both status LEDs with the
// international Morse pattern "GPU FAULT". Uses no heap, timers or NVS writes.
// A dot is one 180 ms unit, dash three; element, letter and word gaps are
// one, three and seven units respectively. The final word gap also separates
// repetitions. Called only when a thermal cutoff is latched and PLED says OFF.
static constexpr uint32_t GPU_FAULT_DOT_MS=180;
static constexpr uint32_t GPU_FAULT_CYCLE_UNITS=92;
inline bool gpuFaultMorseOn(uint32_t elapsedMs) {
    static constexpr const char *letters[]={"--.",".--.","..-","..-.",".-","..-",".-..","-"};
    const uint32_t position=(elapsedMs/GPU_FAULT_DOT_MS)%GPU_FAULT_CYCLE_UNITS;
    uint32_t cursor=0;
    for(unsigned i=0;i<8;++i) {
        const char *p=letters[i];
        while(*p) {
            const uint32_t duration=(*p++=='-')?3:1;
            if(position<cursor+duration)return true;
            cursor+=duration;
            if(*p) {if(position<cursor+1)return false;++cursor;}
        }
        const uint32_t gap=(i==2 || i==7)?7:3;
        if(position<cursor+gap)return false;
        cursor+=gap;
    }
    return false;
}
}

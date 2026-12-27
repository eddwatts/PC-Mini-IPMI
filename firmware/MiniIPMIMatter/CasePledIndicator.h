#pragma once
#include <stdint.h>
#include "GpuFaultMorse.h"
namespace ipmi {
// Raw PLED sampling preserves the motherboard sleep/standby blink waveform.
// Confirmed-off thermal lockout overrides PLED with the same Morse phase as RGB.
inline bool ordinaryCaseLedOn(bool pledSensing, bool pledLit,
                             bool gpuMorseActive, uint32_t elapsedMorseMs) {
    if (gpuMorseActive) return gpuFaultMorseOn(elapsedMorseMs);
    return pledSensing && pledLit;
}
}

#pragma once
#include <stdint.h>
#include <atomic>
#include "FeedbackPolicy.h"

namespace ipmi {
// Shared between the CHIP callback and the main LED loop.
inline std::atomic<uint32_t> identifyUntilMs{0};
// TriggerEffect can be one-shot (no subsequent STOP callback). Ordinary
// IdentifyTime has a separate STOP event, with a bounded failsafe as well.
static constexpr uint32_t IDENTIFY_EFFECT_DURATION_MS=5000U;
static constexpr uint32_t IDENTIFY_SESSION_LIMIT_MS=60000U;
inline uint32_t identifyDeadline(bool enabled,bool triggerEffect,uint32_t now) {
    if(!enabled)return 0;
    uint32_t deadline=now+(triggerEffect?IDENTIFY_EFFECT_DURATION_MS:IDENTIFY_SESSION_LIMIT_MS);
    return deadline?deadline:1; // zero is reserved for disabled, even across millis() rollover
}
inline bool identifyingAt(uint32_t deadline,uint32_t now) {
    return deadline && int32_t(deadline-now)>0;
}
// Never obscure maintenance, power/reset actions, or connectivity/setup faults.
inline bool identifyCanOverlay(FeedbackState state) {
    return state!=FeedbackState::Updating && state!=FeedbackState::Action &&
           state!=FeedbackState::Setup && state!=FeedbackState::Connecting &&
           state!=FeedbackState::ThermalWarning && state!=FeedbackState::ThermalFault &&
           state!=FeedbackState::ThermalCritical;
}
inline FeedbackColor identifyBlink(uint32_t now) {
    return ((now/250U)&1U)?FeedbackColor{0,0,0}:FeedbackColor{255,255,255};
}
}

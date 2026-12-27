#pragma once
#include <stdint.h>

namespace ipmi {
// Debounced, edge-triggered forwarding for an ISOLATED physical case switch.
// PC Lock blocks NEW presses when the PC is off/unknown. A press begun while
// the motherboard PLED confirmed ON is a shutdown press and remains available
// even if PC Lock is engaged during the hold.
// Safety/OTA/firmware maintenance can always cancel a forwarded hold.
enum class CaseButtonEvent : uint8_t { None, Forward, Release };
class CasePowerButton {
public:
    explicit CasePowerButton(uint32_t debounceMs=30): debounceMs_(debounceMs) {}
    CaseButtonEvent poll(bool pressed, bool locked, bool pcConfirmedOn,
                         bool safetyBlocked, bool busy, uint32_t now) {
        if (!initialised_) {
            initialised_=true;
            rawPressed_=stablePressed_=pressed;
            changedAt_=now;
            return CaseButtonEvent::None;
        }
        if (pressed!=rawPressed_) {rawPressed_=pressed;changedAt_=now;}
        // Do not cut off an intentional shutdown hold just because Lock is ON
        // or the PLED turns off during a 6-second forced-off press.
        if (forwarding_ && (safetyBlocked || (locked && !shutdownHold_))) {
            forwarding_=false;
            shutdownHold_=false;
            return CaseButtonEvent::Release;
        }
        if (rawPressed_!=stablePressed_ && uint32_t(now-changedAt_)>=debounceMs_) {
            stablePressed_=rawPressed_;
            if (!stablePressed_) {
                if (forwarding_) {
                    forwarding_=false;
                    shutdownHold_=false;
                    return CaseButtonEvent::Release;
                }
                shutdownHold_=false;
            } else if (!safetyBlocked && !busy && (!locked || pcConfirmedOn)) {
                forwarding_=true;
                shutdownHold_=pcConfirmedOn; // classify at start, not during hold
                return CaseButtonEvent::Forward;
            }
        }
        return CaseButtonEvent::None;
    }
    // Once cancelled, a held input cannot restart without a fresh release/press.
    void cancel() {forwarding_=false;shutdownHold_=false;}
    bool forwarding() const {return forwarding_;}
    bool pressed() const {return stablePressed_;}
    bool shutdownHold() const {return forwarding_ && shutdownHold_;}
private:
    uint32_t debounceMs_;
    uint32_t changedAt_=0;
    bool initialised_=false,rawPressed_=false,stablePressed_=false;
    bool forwarding_=false,shutdownHold_=false;
};
}

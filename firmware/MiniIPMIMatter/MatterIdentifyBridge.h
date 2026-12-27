#pragma once
#include "IdentifyPolicy.h"

// Register after Matter endpoint begin(), before Matter.begin(). CHIP invokes
// the callback, but only the main loop may drive GPIO/RMT or perform PC actions.
// Endpoint lives for the lifetime of the controller (global Matter endpoint).
template <typename Endpoint>
void registerMatterIdentify(Endpoint &endpoint) {
    endpoint.onIdentify([&endpoint](bool enabled) -> bool {
        const auto request=endpoint.getIdentifyRequest();
        ipmi::identifyUntilMs.store(ipmi::identifyDeadline(enabled,request.fromTriggerEffect,millis()),
                                    std::memory_order_relaxed);
        return true;
    });
}

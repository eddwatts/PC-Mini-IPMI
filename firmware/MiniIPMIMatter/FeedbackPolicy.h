#pragma once
#include <stdint.h>
#include "PowerPolicy.h"
namespace ipmi {
struct FeedbackColor {uint8_t r,g,b;};
enum class FeedbackState { Updating,Action,Setup,Connecting,Pairing,Telemetry,PoweredNoTelemetry,UnlitNoTelemetry,Uncertain,ThermalWarning,ThermalFault,ThermalCritical };
struct FeedbackStatus {FeedbackState state;FeedbackColor color;bool blink;};
// One observational status feeds the local WS2812 and the Matter indicator.
// No status is used to issue, enable or escalate a PC command.
inline FeedbackStatus feedbackStatus(bool restart,bool updating,bool action,bool connected,
                                     bool matterReady,bool paired,bool fresh,bool setup,
                                     PowerState power=PowerState::Unknown) {
    if(restart || updating)return {FeedbackState::Updating,{0,255,255},false};
    if(action)return {FeedbackState::Action,{255,0,0},false};
    if(setup)return {FeedbackState::Setup,{255,255,255},true};
    if(!connected)return {FeedbackState::Connecting,{0,0,255},true};
    if(matterReady && !paired)return {FeedbackState::Pairing,{180,0,255},true};
    if(fresh)return {FeedbackState::Telemetry,{0,255,0},false};
    if(power==PowerState::On)return {FeedbackState::PoweredNoTelemetry,{255,100,0},false};
    if(power==PowerState::Off)return {FeedbackState::UnlitNoTelemetry,{0,0,255},false};
    return {FeedbackState::Uncertain,{180,0,255},false};
}
inline FeedbackColor displayedColor(const FeedbackStatus &status,uint32_t now) {
    return status.blink && now%1000>=250?FeedbackColor{0,0,0}:status.color;
}
inline const char *feedbackName(FeedbackState state) {
    switch(state) {
        case FeedbackState::Updating:return "Updating / restarting";
        case FeedbackState::Action:return "Power/reset action active or recent";
        case FeedbackState::Setup:return "Setup Wi-Fi active";
        case FeedbackState::Connecting:return "Wi-Fi disconnected / connecting";
        case FeedbackState::Pairing:return "Waiting for Matter pairing";
        case FeedbackState::Telemetry:return "Fresh PC telemetry";
        case FeedbackState::PoweredNoTelemetry:return "PLED lit; telemetry missing";
        case FeedbackState::UnlitNoTelemetry:return "PLED unlit; telemetry missing";
        case FeedbackState::Uncertain:return "PLED state uncertain; telemetry missing";
        case FeedbackState::ThermalWarning:return "GPU connector temperature warning";
        case FeedbackState::ThermalFault:return "GPU connector sensor disconnected";
        case FeedbackState::ThermalCritical:return "GPU connector thermal emergency";
    }
    return "Unknown";
}
// Only a confirmed PLED-off state with no fresh PC telemetry snapshot is dim.
// Sleep, transitional/unknown PLED and live telemetry retain PC-on brightness.
inline bool caseLedUsesOffBrightness(PowerState pled, bool telemetryFresh) {
    return pled==PowerState::Off && !telemetryFresh;
}
inline bool recentAction(bool haveAction,uint32_t now,uint32_t actionAt,unsigned holdMs=3000) {
    return haveAction && uint32_t(now-actionAt)<holdMs;
}
inline bool statusLightWriteAllowed(bool internalPublication){return internalPublication;}
}

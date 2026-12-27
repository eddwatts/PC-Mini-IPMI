#pragma once
#include "SettingsPage.h"
#include "FeedbackOutputs.h"
#include "ThermalProtection.h"
void loadPinSettings() {
    Preferences prefs;
    if(!prefs.begin("ipmi-pins",true))return;
    ipmi::PinSettings saved;
    const size_t size=prefs.getBytesLength("settings");
    uint8_t bytes[sizeof(saved)];
    const bool found=(size==sizeof(ipmi::LegacyPinSettings) || size==sizeof(ipmi::PreviousPinSettings) || size==sizeof(saved)) &&
        prefs.getBytes("settings",bytes,size)==size && !ipmi::decodePinRecord(bytes,size,saved);
    prefs.end();
    if(found)pinConfig=saved;
}
void sendSettings() {
    if(!authorised())return;
    String out="{";
    const char *names[]={"profile","power","reset","pled","hdd","rgb","rgb_order","external_rgb","external_rgb_order","case_pled_out","on_brightness","off_brightness"};
    const unsigned values[]={pinConfig.profile,pinConfig.power,pinConfig.reset,pinConfig.pled,pinConfig.hdd,
        pinConfig.rgb,pinConfig.rgbOrder,pinConfig.externalRgb,pinConfig.externalRgbOrder,pinConfig.casePled,
        pinConfig.externalBrightness,pinConfig.externalOffBrightness};
    for(unsigned i=0;i<12;++i){if(i)out+=',';out+=jsonText(names[i])+":"+String(values[i]);}
    out+=",\"power_control_enabled\":"+String(ENABLE_POWER_CONTROL?"true":"false")+"}";
    server.send(200,"application/json",out);
}
void saveSettings() {
    if(!authorised())return;
    if(!mutationHeaderOk() || server.header("X-Confirm")!="YES") {
        apiError(403,"Confirm controller restart with the settings request");return;
    }
    const char *names[]={"profile","power","reset","pled","hdd","rgb","rgb_order","external_rgb","external_rgb_order","case_pled_out","on_brightness","off_brightness"};
    ipmi::PinSettings proposed;
    uint8_t *values[]={&proposed.profile,&proposed.power,&proposed.reset,&proposed.pled,&proposed.hdd,
        &proposed.rgb,&proposed.rgbOrder,&proposed.externalRgb,&proposed.externalRgbOrder,&proposed.casePled,
        &proposed.externalBrightness,&proposed.externalOffBrightness};
    if(server.args()!=12){apiError(400,"Expected exactly eleven settings fields");return;}
    for(unsigned i=0;i<12;++i) {
        unsigned count=0;
        for(int j=0;j<server.args();++j)if(server.argName(j)==names[i])++count;
        if(count!=1 || !ipmi::parseSetting(server.arg(names[i]).c_str(),*values[i])) {
            apiError(400,"Invalid or duplicate settings field");return;
        }
    }
    if(const char *error=ipmi::validatePins(proposed)){apiError(400,error);return;}
    if(ENABLE_CASE_POWER_INPUT && !casePowerPinAvailable(proposed)) {
        apiError(400,"GPIO11 is reserved for the physical case power button");return;
    }
    if(const char *err=ipmi::thermalSettingsError(thermalConfig,proposed)){apiError(400,err);return;}
    portENTER_CRITICAL(&commandMux);
    bool blocked=otaBusy || matterCommandPending || relayActive || lockoutRemaining(millis()) || restartAt;
    if(!blocked)otaBusy=true; // Reserve maintenance so Matter cannot queue an action.
    portEXIT_CRITICAL(&commandMux);
    if(blocked){apiError(409,"Wait for the current action, cooldown or update to finish");return;}
    relaysOff();stopHdd();pollFeedback(millis());pollMatterPublish(true);
    Preferences prefs;
    bool saved=false;
    if(prefs.begin("ipmi-pins",false)) {
        saved=prefs.putBytes("settings",&proposed,sizeof(proposed))==sizeof(proposed);
        prefs.end();
    }
    if(!saved){otaBusy=false;startHdd();apiError(500,"Could not save settings; current pins retained");return;}
    // Keep current GPIO assignments until reboot; never switch outputs live.
    logEvent("GPIO/LED settings saved; restarting controller");
    clearFeedbackOnRestart=true;
    server.send(200,"application/json","{\"saved\":true,\"restarting\":true}");
    restartAt=millis()+1000;
}


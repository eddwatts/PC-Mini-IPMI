#pragma once
#include "SettingsPage.h"
#include "FeedbackOutputs.h"
#include "ThermalProtection.h"
void loadPinSettings() {
    Preferences prefs;
    if(prefs.begin("ipmi-pins",true)) {
        ipmi::PinSettings saved;
        const size_t size=prefs.getBytesLength("settings");
        uint8_t bytes[sizeof(saved)];
        const bool found=(size==sizeof(ipmi::LegacyPinSettings) || size==sizeof(saved)) &&
            prefs.getBytes("settings",bytes,size)==size && !ipmi::decodePinRecord(bytes,size,saved);
        prefs.end();
        if(found)pinConfig=saved;
        return; // Corrupt or missing record in existing namespace: retain legacy defaults.
    }
    if(!freshPinInstallation())return;
    // Persist a new PCB preset before using its output pin. Otherwise a setup
    // reboot would look like an old configured device and revert to generic.
    const auto fresh=ipmi::preset(ipmi::BoardProfile::RevMN);
    if(prefs.begin("ipmi-pins",false)) {
        const bool saved=prefs.putBytes("settings",&fresh,sizeof(fresh))==sizeof(fresh);
        prefs.end();
        if(saved)pinConfig=fresh;
    }
}
void sendSettings() {
    if(!authorised())return;
    String out="{";
    const char *names[]={"profile","power","reset","pled","hdd","rgb","rgb_order","external_rgb","external_rgb_order","case_pled_out","on_brightness","off_brightness","case_power_in"};
    const unsigned values[]={pinConfig.profile,pinConfig.power,pinConfig.reset,pinConfig.pled,pinConfig.hdd,
        pinConfig.rgb,pinConfig.rgbOrder,pinConfig.externalRgb,pinConfig.externalRgbOrder,pinConfig.casePled,
        pinConfig.externalBrightness,pinConfig.externalOffBrightness,pinConfig.casePower};
    for(unsigned i=0;i<13;++i){if(i)out+=',';out+=jsonText(names[i])+":"+String(values[i]);}
    out+=",\"power_control_enabled\":"+String(ENABLE_POWER_CONTROL?"true":"false")+"}";
    server.send(200,"application/json",out);
}
void saveSettings() {
    if(!authorised())return;
    if(!mutationHeaderOk() || server.header("X-Confirm")!="YES") {
        apiError(403,"Confirm controller restart with the settings request");return;
    }
    const char *names[]={"profile","power","reset","pled","hdd","rgb","rgb_order","external_rgb","external_rgb_order","case_pled_out","on_brightness","off_brightness","case_power_in"};
    ipmi::PinSettings proposed;
    uint8_t *values[]={&proposed.profile,&proposed.power,&proposed.reset,&proposed.pled,&proposed.hdd,
        &proposed.rgb,&proposed.rgbOrder,&proposed.externalRgb,&proposed.externalRgbOrder,&proposed.casePled,
        &proposed.externalBrightness,&proposed.externalOffBrightness,&proposed.casePower};
    if(server.args()!=13){apiError(400,"Expected exactly thirteen settings fields");return;}
    for(unsigned i=0;i<13;++i) {
        unsigned count=0;
        for(int j=0;j<server.args();++j)if(server.argName(j)==names[i])++count;
        if(count!=1 || !ipmi::parseSetting(server.arg(names[i]).c_str(),*values[i])) {
            apiError(400,"Invalid or duplicate settings field");return;
        }
    }
    if(const char *error=ipmi::validatePins(proposed)){apiError(400,error);return;}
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


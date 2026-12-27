#pragma once
#include "StatusColours.h"
#include "PinSettings.h"
// Palette is stored separately from the GPIO record. A missing or invalid blob
// always falls back to the original nine status colours, including on upgrades.
void loadStatusColours() {
    Preferences prefs;
    if(!prefs.begin("ipmi-colours",true))return;
    ipmi::StatusColours candidate;
    const size_t size=prefs.getBytesLength("settings");
    uint8_t bytes[sizeof(candidate)];
    const bool valid=size==sizeof(candidate) &&
        prefs.getBytes("settings",bytes,size)==size && ipmi::decodeStatusColours(bytes,size,candidate);
    prefs.end();
    if(valid)colourConfig=candidate;
}
void sendColours() {
    if(!authorised())return;
    String out="{\"states\":[";
    for(unsigned i=0;i<ipmi::STATUS_COUNT;++i) {
        if(i)out+=',';
        out+="{\"id\":"+String(i)+",\"name\":"+
            jsonText(ipmi::feedbackName(static_cast<ipmi::FeedbackState>(i)))+
            ",\"colour\":"+String(colourConfig.choices[i])+"}";
    }
    out+="],\"palette\":[";
    for(unsigned i=0;i<ipmi::STATUS_PALETTE_COUNT;++i) {
        if(i)out+=',';
        const auto &item=ipmi::STATUS_PALETTE[i];
        out+="{\"name\":"+jsonText(item.name)+",\"rgb\":["+
            String(item.rgb.r)+","+String(item.rgb.g)+","+String(item.rgb.b)+"]}";
    }
    ipmi::StatusColours defaults;
    out+="],\"defaults\":[";
    for(unsigned i=0;i<ipmi::STATUS_COUNT;++i){if(i)out+=',';out+=String(defaults.choices[i]);}
    out+="]}";
    server.send(200,"application/json",out);
}
void saveColours() {
    if(!authorised())return;
    if(!mutationHeaderOk() || server.header("X-Confirm")!="YES") {
        apiError(403,"Confirm the status colour settings request");return;
    }
    if(server.args()!=int(ipmi::STATUS_COUNT)) {
        apiError(400,"Expected exactly nine status colour fields");return;
    }
    ipmi::StatusColours proposed;
    for(unsigned i=0;i<ipmi::STATUS_COUNT;++i) {
        String name="state_"+String(i);
        unsigned count=0;
        for(int j=0;j<server.args();++j)if(server.argName(j)==name)++count;
        if(count!=1 || !ipmi::parseSetting(server.arg(name.c_str()).c_str(),proposed.choices[i])) {
            apiError(400,"Invalid or duplicate status colour field");return;
        }
    }
    if(!ipmi::validStatusColours(proposed)) {apiError(400,"Unknown status colour selection");return;}
    portENTER_CRITICAL(&commandMux);
    const bool busy=otaBusy || restartAt || relayActive || matterCommandPending || lockoutRemaining(millis());
    portEXIT_CRITICAL(&commandMux);
    if(busy){apiError(409,"Wait for the current action or update to finish");return;}
    Preferences prefs;
    bool saved=false;
    if(prefs.begin("ipmi-colours",false)) {
        saved=prefs.putBytes("settings",&proposed,sizeof(proposed))==sizeof(proposed);
        prefs.end();
    }
    if(!saved){apiError(500,"Could not save status colours; current colours retained");return;}
    // This handler runs on the main web/feedback loop; no GPIO changes, reboot
    // or user-accessible Matter control are needed to apply the new colours.
    colourConfig=proposed;
    logEvent("Status colours updated");
    pollFeedback(millis());
    pollMatterPublish(true);
    server.send(200,"application/json","{\"saved\":true,\"applied\":true}");
}

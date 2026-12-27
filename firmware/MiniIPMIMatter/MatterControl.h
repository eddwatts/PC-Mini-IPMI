#pragma once
#include "MatterPolicy.h"
#include "MatterIdentifyBridge.h"
#include "StatusLightEndpoint.h"
MatterOnOffPlugin matterPower,matterReset,matterForceOff;
MatterTemperatureSensor matterCpuTemp,matterGpuTemp;
StatusLightEndpoint matterStatusLight;
// Callback and publication work run on the CHIP task. GPIO, timers, Scarab and
// the web server are owned by loop(). Never pulse an output in a CHIP callback.
bool matterInternalUpdate=false;
struct MatterSnapshot {bool power,reset,force;bool cpuValid,gpuValid;int16_t cpu,gpu;ipmi::FeedbackColor statusColor;};
MatterSnapshot matterSnapshot={};
bool matterPublishPending=false;
void refreshMatterGate() {
    uint32_t now=millis();auto state=hardwareState(now);
    portENTER_CRITICAL(&commandMux);
    gatePower=state;gateBusy=otaBusy || relayActive || casePowerButton.forwarding() || psuTripRequested() ||
        thermalCutoffPhase!=ThermalCutoffPhase::Idle || lockoutRemaining(now);
    gateUpdatedAt=now;
    portEXIT_CRITICAL(&commandMux);
}
void logMatterRequest(unsigned id,bool on,const char *outcome) {
    char action[28];snprintf(action,sizeof(action),"%s %s",id==1?"PC Power":id==2?"PC Reset":"PC Force Off",on?"ON":"OFF");
    logControlRequest("Matter",action,outcome);
}
bool queueMatterCommand(unsigned id,bool on) {
    if(matterInternalUpdate)return true;
    if(id>1 && !EXPOSE_MATTER_RECOVERY){logMatterRequest(id,on,"refused: recovery not exposed");return false;}
    const char *action=ipmi::matterAction(id,on);
    if(!action){logMatterRequest(id,on,"ignored: recovery OFF does nothing");return id>1 && !on;}
    if(!matterCommands){logMatterRequest(id,on,"refused: command queue unavailable");return false;}
    uint32_t now=millis();
    portENTER_CRITICAL(&commandMux);
    const char *error=matterCommandPending?"refused: another command queued":ipmi::matterQueueError(id,on,
        ENABLE_POWER_CONTROL && ENABLE_MATTER_POWER_CONTROL && ENABLE_PLED,
        gateBusy || otaBusy || relayActive,gatePower,uint32_t(now-gateUpdatedAt),250);
    bool allowed=!error;
    if(allowed)matterCommandPending=true;
    portEXIT_CRITICAL(&commandMux);
    if(!allowed){logMatterRequest(id,on,error);return false;}
    MatterCommand command={id,on,now};
    if(xQueueSend(matterCommands,&command,0)==pdTRUE){logMatterRequest(id,on,"queued");return true;}
    portENTER_CRITICAL(&commandMux);matterCommandPending=false;portEXIT_CRITICAL(&commandMux);
    logMatterRequest(id,on,"refused: command queue full");return false;
}
void processMatterCommands() {
    MatterCommand command;
    if(!matterCommands || xQueueReceive(matterCommands,&command,0)!=pdTRUE)return;
    if(uint32_t(millis()-command.receivedAt)>MATTER_COMMAND_MAX_AGE_MS)logEvent("Expired Matter command discarded");
    else {
        const char *action=ipmi::matterAction(command.id,command.on);
        if(action) {
            auto result=runPowerAction(action,"Matter",command.id==1);
            if(result.error)logControlRequest("Matter",action,result.error);
            else if(!result.changed)logControlRequest("Matter",action,"no change: power already matches");
        }
    }
    refreshMatterGate();
    portENTER_CRITICAL(&commandMux);matterCommandPending=false;portEXIT_CRITICAL(&commandMux);
}
void publishMatter(intptr_t) {
    portENTER_CRITICAL(&commandMux);auto snapshot=matterSnapshot;portEXIT_CRITICAL(&commandMux);
    matterInternalUpdate=true;
    matterPower.setOnOff(snapshot.power);
    if(EXPOSE_MATTER_RECOVERY){matterReset.setOnOff(snapshot.reset);matterForceOff.setOnOff(snapshot.force);}
    using namespace chip::app::Clusters;
    auto cpu=esp_matter_nullable_int16(snapshot.cpuValid?nullable<int16_t>(snapshot.cpu):nullable<int16_t>());
    auto gpu=esp_matter_nullable_int16(snapshot.gpuValid?nullable<int16_t>(snapshot.gpu):nullable<int16_t>());
    matterCpuTemp.updateAttributeVal(TemperatureMeasurement::Id,TemperatureMeasurement::Attributes::MeasuredValue::Id,&cpu);
    matterGpuTemp.updateAttributeVal(TemperatureMeasurement::Id,TemperatureMeasurement::Attributes::MeasuredValue::Id,&gpu);
    matterStatusLight.publish(snapshot.statusColor);
    matterInternalUpdate=false;
    portENTER_CRITICAL(&commandMux);matterPublishPending=false;portEXIT_CRITICAL(&commandMux);
}
void pollMatterPublish(bool force=false) {
    if(!matterStarted || (otaBusy && !force))return;
    static bool lastPaired=Matter.isDeviceCommissioned();
    const bool paired=Matter.isDeviceCommissioned();
    if(paired!=lastPaired){logEvent(paired?"Matter pairing completed":"Matter pairings removed");lastPaired=paired;}
    static uint32_t lastPublish=0;
    uint32_t now=millis();if(!force && uint32_t(now-lastPublish)<1000)return;lastPublish=now;
    static bool lastKnownPower=false;
    auto power=hardwareState(now);
    if(power==ipmi::PowerState::On || power==ipmi::PowerState::Off)lastKnownPower=power==ipmi::PowerState::On;
    MatterSnapshot next={};next.power=lastKnownPower;
    next.statusColor=currentFeedback(now).color;
    next.reset=relayActive && activeActionKind==ActionKind::Reset;
    next.force=relayActive && activeActionKind==ActionKind::ForceOff;
    bool fresh=telemetry.fresh(now,TELEMETRY_TIMEOUT_MS);
    next.cpuValid=ipmi::matterTemperature(telemetry.cpuTemp,fresh,next.cpu);
    next.gpuValid=ipmi::matterTemperature(telemetry.gpuTemp,fresh,next.gpu);
    portENTER_CRITICAL(&commandMux);
    matterSnapshot=next;bool schedule=!matterPublishPending;
    if(schedule)matterPublishPending=true;
    portEXIT_CRITICAL(&commandMux);
    if(schedule && chip::DeviceLayer::PlatformMgr().ScheduleWork(publishMatter,0)!=CHIP_NO_ERROR) {
        portENTER_CRITICAL(&commandMux);matterPublishPending=false;portEXIT_CRITICAL(&commandMux);
    }
}
void setupMatter() {
    if(!ENABLE_MATTER)return;
    if(!stationNetworkReady){logEvent("Matter deferred until Arduino Wi-Fi station is ready");return;}
    bool ok=Matter.selectNetwork(MATTER_NETWORK_WIFI);
    ok=matterPower.begin(false) && ok;
    if(EXPOSE_MATTER_RECOVERY){ok=matterReset.begin(false) && ok;ok=matterForceOff.begin(false) && ok;}
    ok=matterCpuTemp.begin(0.0) && ok;ok=matterGpuTemp.begin(0.0) && ok;
    // Append after the original five endpoints; do not renumber existing devices.
    const auto initialColour=currentFeedback(millis()).color;
    ok=matterStatusLight.begin(true,espRgbColorToHsvColor({initialColour.r,initialColour.g,initialColour.b})) && ok;
    if(!ok){logEvent("Matter endpoint creation failed; controls locked");return;}
    matterPower.setTagList({MatterTags::Switches::createCustomTag("PC Power")});
    if(EXPOSE_MATTER_RECOVERY) {
        matterReset.setTagList({MatterTags::Switches::createCustomTag("PC Reset")});
        matterForceOff.setTagList({MatterTags::Switches::createCustomTag("PC Force Off")});
    }
    matterStatusLight.setTagList({MatterTags::Switches::createCustomTag("PC Status")});
    matterCpuTemp.setTagList({MatterTags::Number::One});matterGpuTemp.setTagList({MatterTags::Number::Two});
    using namespace chip::app::Clusters;
    auto missing=esp_matter_nullable_int16(nullable<int16_t>());
    matterCpuTemp.setAttributeVal(TemperatureMeasurement::Id,TemperatureMeasurement::Attributes::MeasuredValue::Id,&missing);
    matterGpuTemp.setAttributeVal(TemperatureMeasurement::Id,TemperatureMeasurement::Attributes::MeasuredValue::Id,&missing);
    // Attach to all existing endpoints: an Identify request for any one of the
    // PC controls, sensors or status light identifies this physical controller.
    // No extra endpoint, credential, GPIO or power-control command is created.
    registerMatterIdentify(matterPower);
    if(EXPOSE_MATTER_RECOVERY){registerMatterIdentify(matterReset);registerMatterIdentify(matterForceOff);}
    registerMatterIdentify(matterCpuTemp);registerMatterIdentify(matterGpuTemp);
    registerMatterIdentify(matterStatusLight);
    matterPower.onChange([](bool on){return queueMatterCommand(1,on);});
    if(EXPOSE_MATTER_RECOVERY) {
        matterReset.onChange([](bool on){return queueMatterCommand(2,on);});
        matterForceOff.onChange([](bool on){return queueMatterCommand(3,on);});
    }
    Matter.setDeviceName(deviceName.c_str());
    Matter.setProductName("PC Mini IPMI");Matter.setVendorName("PC Mini IPMI");
    Matter.begin();matterStarted=Matter.getManualPairingCode().length()>0;
    logEvent(matterStarted?"Matter Wi-Fi stack started":"Matter stack failed to start");
    if(matterStarted)logEvent(Matter.isDeviceCommissioned()?"Matter pairing restored":"Matter ready for pairing");
}
void sendMatterStatus() {
    if(!authorised())return;
    String out="{\"device_name\":"+jsonText(deviceName.c_str())+",\"started\":"+String(matterStarted?"true":"false")+",\"paired\":"+String(matterStarted && Matter.isDeviceCommissioned()?"true":"false");
    if(matterStarted && !Matter.isDeviceCommissioned())out+=",\"pairing_code\":"+jsonText(Matter.getManualPairingCode().c_str())+",\"qr_url\":"+jsonText(Matter.getOnboardingQRCodeUrl().c_str());
    out+=",\"endpoints\":{\"power\":"+String(matterPower.getEndPointId())+",\"reset\":"+String(matterReset.getEndPointId())+",\"force_off\":"+String(matterForceOff.getEndPointId())+",\"cpu_temperature\":"+String(matterCpuTemp.getEndPointId())+",\"gpu_temperature\":"+String(matterGpuTemp.getEndPointId())+",\"status_light\":"+String(matterStatusLight.getEndPointId())+"},\"status_text\":"+jsonText(ipmi::feedbackName(currentFeedback(millis()).state))+"}";
    server.send(200,"application/json",out);
}

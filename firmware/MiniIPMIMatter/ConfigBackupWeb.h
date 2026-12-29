#pragma once
#include "DeviceSettings.h"
#include "PinSettings.h"
#include "ThermalProtection.h"
#include "StatusColours.h"

static constexpr const char *BACKUP_FIELDS[]={"profile","power","reset","pled","hdd","rgb","rgb_order","external_rgb","external_rgb_order","case_pled_out","on_brightness","off_brightness","case_power_in"};
static constexpr const char *BACKUP_THERMAL_FIELDS[]={"gpio_a","gpio_b","sensor_type_a","sensor_type_b","warning_c","critical_c","rise_tenths","auto_shutdown","protection_enabled"};

void sendConfigBackup() {
    if(!authorised())return;
    const unsigned values[]={pinConfig.profile,pinConfig.power,pinConfig.reset,pinConfig.pled,pinConfig.hdd,
        pinConfig.rgb,pinConfig.rgbOrder,pinConfig.externalRgb,pinConfig.externalRgbOrder,pinConfig.casePled,
        pinConfig.externalBrightness,pinConfig.externalOffBrightness,pinConfig.casePower};
    String out="{\"format\":\"pc-mini-ipmi-config\",\"version\":6,\"device_name\":"+jsonText(deviceName.c_str())+",\"pins\":{";
    for(unsigned i=0;i<13;++i){if(i)out+=',';out+=jsonText(BACKUP_FIELDS[i])+":"+String(values[i]);}
    const unsigned thermalValues[]={thermalConfig.gpioA,thermalConfig.gpioB,thermalConfig.sensorTypeA,
        thermalConfig.sensorTypeB,thermalConfig.warningC,thermalConfig.criticalC,
        thermalConfig.riseTenthsCPerSec,unsigned(ipmi::thermalAutoShutdown(thermalConfig)),
        unsigned(ipmi::thermalProtectionEnabled(thermalConfig))};
    out+="},\"thermal\":{";
    for(unsigned i=0;i<9;++i){if(i)out+=',';out+=jsonText(BACKUP_THERMAL_FIELDS[i])+":"+String(thermalValues[i]);}
    out+="},\"status_colours\":[";
    for(unsigned i=0;i<ipmi::STATUS_COUNT;++i){if(i)out+=',';out+=String(colourConfig.choices[i]);}
    out+="]}";
    server.sendHeader("Content-Disposition","attachment; filename=pc-mini-ipmi-config.json");
    server.send(200,"application/json",out);
}

// Restore requires every field and validates everything before touching NVS.
// Network and web credentials are always retained from this controller.
void importConfigBackup() {
    if(!authorised())return;
    if(!mutationHeaderOk() || server.header("X-Confirm")!="YES"){
        apiError(403,"Confirm configuration restore and controller restart");return;
    }
    if(setupActive || !configOk || !wifiConfigOk){apiError(409,"Complete network setup before restoring settings");return;}
    const bool oldBackup=server.arg("version")=="2";
    const bool previousBackup=server.arg("version")=="3";
    const bool newBackup=server.arg("version")=="4";
    const bool v5Backup=server.arg("version")=="5";
    const bool latestBackup=server.arg("version")=="6";
    const bool hasThermal=newBackup || v5Backup || latestBackup;
    if(server.arg("format")!="pc-mini-ipmi-config" || (!oldBackup && !previousBackup && !hasThermal) ||
       server.args()!=(oldBackup?23:(latestBackup?34:v5Backup?33:newBackup?32:24))){
        apiError(400,"Expected complete configuration backup version 2, 3, 4, 5 or 6");return;
    }
    const char *fields[]={"format","version","device_name"};
    for(const char *field:fields){unsigned n=0;for(int i=0;i<server.args();++i)if(server.argName(i)==field)++n;
        if(n!=1){apiError(400,"Missing or duplicate backup metadata");return;}}
    const String name=server.arg("device_name");
    if(name.length()!=strlen(name.c_str())){apiError(400,"Invalid device name");return;}
    ipmi::NamedNetworkSettings network;
    if(const char *err=ipmi::packNetworkRecord(network,wifiSsid.c_str(),wifiPassword.c_str(),
            webUsername.c_str(),webPassword.c_str(),name.c_str())){apiError(400,err);return;}
    ipmi::PinSettings pins;
    uint8_t *targets[]={&pins.profile,&pins.power,&pins.reset,&pins.pled,&pins.hdd,&pins.rgb,
        &pins.rgbOrder,&pins.externalRgb,&pins.externalRgbOrder,&pins.casePled,
        &pins.externalBrightness,&pins.externalOffBrightness,&pins.casePower};
    for(unsigned i=0;i<(oldBackup?11U:latestBackup?13U:12U);++i){
        const unsigned fieldIndex=oldBackup && i>=9?i+1:i;
        unsigned n=0;
        for(int j=0;j<server.args();++j)if(server.argName(j)==BACKUP_FIELDS[fieldIndex])++n;
        if(n!=1 || !ipmi::parseSetting(server.arg(BACKUP_FIELDS[fieldIndex]).c_str(),*targets[fieldIndex])){
            apiError(400,"Missing, duplicate or invalid GPIO setting");return;
        }
    }
    if(!latestBackup){
        if(pins.profile>2){apiError(400,"Invalid legacy board preset");return;}
        ipmi::restoreLegacyCaseInput(pins);
    }
    if(const char *err=ipmi::validatePins(pins)){apiError(400,err);return;}
    // Older backups did not carry thermal settings; keep existing config for v2/v3.
    ipmi::ThermalSettings therm=thermalConfig;
    if(hasThermal){
        uint8_t requestShutdown=0,requestEnabled=1; // v4 backups predate the master switch
        uint8_t *targets[]={&therm.gpioA,&therm.gpioB,&therm.sensorTypeA,&therm.sensorTypeB,
            &therm.warningC,&therm.criticalC,&therm.riseTenthsCPerSec,&requestShutdown,&requestEnabled};
        for(unsigned i=0;i<((latestBackup || v5Backup)?9U:8U);++i){
            unsigned n=0;
            for(int j=0;j<server.args();++j)if(server.argName(j)==BACKUP_THERMAL_FIELDS[i])++n;
            if(n!=1 || !ipmi::parseSetting(server.arg(BACKUP_THERMAL_FIELDS[i]).c_str(),*targets[i])){
                apiError(400,"Missing, duplicate or invalid thermal setting");return;
            }
        }
        if(requestShutdown>1 || requestEnabled>1){apiError(400,"Invalid thermal enable or cutoff value");return;}
        ipmi::setThermalOptions(therm,requestEnabled,requestShutdown);
    }
    if(const char *err=ipmi::thermalSettingsError(therm,pins)){apiError(400,err);return;}
    // Do not silently arm automatic power control when restoring on a different board.
    // Require it to have been explicitly enabled and tested through /api/thermal first.
    if(hasThermal && ipmi::thermalAutoShutdown(therm) && !ipmi::thermalAutoShutdown(thermalConfig)){
        apiError(423,"Enable and test automatic thermal cutoff on this board before restoring an armed backup");return;
    }
    ipmi::StatusColours colours;
    for(unsigned i=0;i<ipmi::STATUS_COUNT;++i){String field="state_"+String(i);unsigned n=0;
        for(int j=0;j<server.args();++j)if(server.argName(j)==field)++n;
        if(n!=1 || !ipmi::parseSetting(server.arg(field).c_str(),colours.choices[i])){
            apiError(400,"Invalid status colour mapping");return;
        }
    }
    if(!ipmi::validStatusColours(colours)){apiError(400,"Unsupported status colour");return;}
    portENTER_CRITICAL(&commandMux);
    const bool busy=otaBusy || restartAt || relayActive || matterCommandPending || lockoutRemaining(millis());
    if(!busy)otaBusy=true;
    portEXIT_CRITICAL(&commandMux);
    if(busy){apiError(409,"Wait for the current power action or update");return;}
    relaysOff();stopHdd();pollFeedback(millis());pollMatterPublish(true);
    // NVS namespaces are independent (including the thermal settings record).
    // If any write fails, attempt rollback and report incomplete restoration.
    auto writeBlob=[](const char *ns,const void *value,size_t length)->bool {
        Preferences p;if(!p.begin(ns,false))return false;
        bool ok=p.putBytes("settings",value,length)==length;p.end();return ok;
    };
    const bool a=writeBlob("ipmi-pins",&pins,sizeof(pins));
    const bool b=a && writeBlob("ipmi-colours",&colours,sizeof(colours));
    const bool c=b && writeBlob("ipmi-network",&network,sizeof(network));
    const bool d=c && (!hasThermal || writeBlob("ipmi-thermal",&therm,sizeof(therm)));
    if(!d){
        bool restored=true;
        // Restore the original in-memory settings to all namespaces, even if
        // the failed import had already stored one or two of the records.
        ipmi::NamedNetworkSettings original;
        const char *err=ipmi::packNetworkRecord(original,wifiSsid.c_str(),wifiPassword.c_str(),
             webUsername.c_str(),webPassword.c_str(),deviceName.c_str());
        if(err)restored=false;
        restored=writeBlob("ipmi-pins",&pinConfig,sizeof(pinConfig)) && restored;
        restored=writeBlob("ipmi-colours",&colourConfig,sizeof(colourConfig)) && restored;
        if(!err)restored=writeBlob("ipmi-network",&original,sizeof(original)) && restored;
        if(hasThermal)restored=writeBlob("ipmi-thermal",&thermalConfig,sizeof(thermalConfig)) && restored;
        otaBusy=false;startHdd();
        apiError(500,restored?"Import failed; original settings restored":"Import failed; rollback incomplete. Inspect configuration before reboot");return;
    }
    clearFeedbackOnRestart=true;
    logEvent("Configuration imported; credentials retained; restarting");
    server.send(200,"application/json","{\"imported\":true,\"restarting\":true}");
    restartAt=millis()+1000;
}

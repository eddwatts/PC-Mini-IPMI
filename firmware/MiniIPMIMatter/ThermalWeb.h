#pragma once
void sendThermalSettings() {
    if(!authorised())return;
    String out="{\"gpio_a\":"+String(thermalConfig.gpioA)+",\"gpio_b\":"+String(thermalConfig.gpioB)+
       ",\"sensor_type_a\":"+String(thermalConfig.sensorTypeA)+
       ",\"sensor_type_b\":"+String(thermalConfig.sensorTypeB)+
       ",\"warning_c\":"+String(thermalConfig.warningC)+",\"critical_c\":"+String(thermalConfig.criticalC)+
       ",\"rise_tenths\":"+String(thermalConfig.riseTenthsCPerSec)+
       ",\"auto_shutdown\":"+String(ipmi::thermalAutoShutdown(thermalConfig)?"true":"false")+
       ",\"protection_enabled\":"+String(ipmi::thermalProtectionEnabled(thermalConfig)?"true":"false")+
       ",\"pin_conflict\":"+String(!thermalInputsOk?"true":"false")+
       ",\"outputs_enabled\":"+String(ENABLE_POWER_CONTROL && ENABLE_PLED?"true":"false")+"}";
    server.send(200,"application/json",out);
}
void saveThermalSettings() {
    if(!authorised())return;
    if(!mutationHeaderOk() || server.header("X-Confirm")!="YES"){
        apiError(403,"Confirm the thermistor wiring and protection settings");return;
    }
    const char *names[]={"gpio_a","gpio_b","sensor_type_a","sensor_type_b","warning_c","critical_c","rise_tenths","auto_shutdown","protection_enabled"};
    if(server.args()!=9){apiError(400,"Expected nine thermal settings fields");return;}
    ipmi::ThermalSettings candidate;
    uint8_t requestedShutdown=0, requestedEnabled=0;
    uint8_t *fields[]={&candidate.gpioA,&candidate.gpioB,&candidate.sensorTypeA,&candidate.sensorTypeB,
      &candidate.warningC,&candidate.criticalC,&candidate.riseTenthsCPerSec,&requestedShutdown,&requestedEnabled};
    for(unsigned i=0;i<9;++i){
        unsigned count=0;
        for(int j=0;j<server.args();++j)if(server.argName(j)==names[i])++count;
        if(count!=1 || !ipmi::parseSetting(server.arg(names[i]).c_str(),*fields[i])) {
            apiError(400,"Invalid or duplicate thermal field");return;
        }
    }
    if(requestedShutdown>1 || requestedEnabled>1){apiError(400,"Invalid protection or shutdown option");return;}
    ipmi::setThermalOptions(candidate,requestedEnabled,requestedShutdown);
    if(const char *error=ipmi::thermalSettingsError(candidate,pinConfig)){
        apiError(400,error);return;
    }
    if(ipmi::thermalAutoShutdown(candidate) && !(ENABLE_POWER_CONTROL && ENABLE_PLED)) {
        apiError(423,"Automatic cutoff needs ENABLE_POWER_CONTROL and wired PLED confirmation");return;
    }
    if(ipmi::thermalAutoShutdown(candidate) &&
       !((candidate.sensorTypeA!=ipmi::THERMISTOR_DISABLED && thermalMonitor.probes[0].state==ipmi::ProbeState::Active) ||
         (candidate.sensorTypeB!=ipmi::THERMISTOR_DISABLED && thermalMonitor.probes[1].state==ipmi::ProbeState::Active))){
        apiError(423,"Connect and validate at least one thermistor before arming automatic cutoff");return;
    }
    if(relayActive || otaBusy || restartAt || matterCommandPending || thermalLatched || lockoutRemaining(millis())){
        apiError(409,"Power action, thermal lockout or maintenance is active");return;
    }
    Preferences prefs;bool ok=false;
    if(prefs.begin("ipmi-thermal",false)){
        ok=prefs.putBytes("settings",&candidate,sizeof(candidate))==sizeof(candidate);
        prefs.end();
    }
    if(!ok){apiError(500,"NVS could not save thermal settings");return;}
    logEvent("Thermal settings saved; restarting");
    server.send(200,"application/json","{\"saved\":true,\"restarting\":true}");
    restartAt=millis()+1000;
}
void clearThermalAlarm() {
    if(!authorised())return;
    if(!mutationHeaderOk() || server.header("X-Confirm")!="YES") {
        apiError(403,"Explicit confirmation required to release thermal lockout");return;
    }
    if(!thermalSafeToClear(millis())){
        apiError(409,"PC must be confirmed off, all connected sensors healthy and below warning minus 5 C");return;
    }
    Preferences prefs;bool ok=false;
    if(prefs.begin("ipmi-thermal",false)){
        ok=prefs.putBool("latched",false)==1;prefs.end();
    }
    if(!ok){apiError(500,"Unable to persist alarm release; lockout retained");return;}
    thermalLatched=false;thermalLatchStorageFailed=false;
    applyPsuTrip(); // Still held if manual lock or storage safety fault remains.
    thermalMonitor.emergency=false;
    thermalCutoffPhase=ThermalCutoffPhase::Idle;
    logEvent("THERMAL: alarm manually cleared while PC off");
    server.send(200,"application/json","{\"cleared\":true}");
}

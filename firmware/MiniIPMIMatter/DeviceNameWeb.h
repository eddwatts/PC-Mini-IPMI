#pragma once
void sendDeviceName() {
    if(setupActive){if(!setupAccessAllowed())return;}
    else if(!authorised())return;
    server.send(200,"application/json",String("{\"device_name\":")+jsonText(deviceName.c_str())+"}");
}
void saveDeviceName() {
    if(!authorised())return;
    if(!mutationHeaderOk() || server.header("X-Confirm")!="YES") {
        apiError(403,"Confirm device name save and controller restart");return;
    }
    if(setupActive || !configOk || !wifiConfigOk) {
        apiError(409,"Save the device name together with Wi-Fi on the setup page");return;
    }
    if(server.args()!=1 || server.argName(0)!="device_name") {
        apiError(400,"Expected exactly one device_name field");return;
    }
    const String name=server.arg("device_name");
    if(name.length()!=strlen(name.c_str())){apiError(400,"Invalid device name");return;}
    ipmi::NamedNetworkSettings proposed;
    if(const char *error=ipmi::packNetworkRecord(proposed,wifiSsid.c_str(),wifiPassword.c_str(),
        webUsername.c_str(),webPassword.c_str(),name.c_str())){apiError(400,error);return;}
    portENTER_CRITICAL(&commandMux);
    const bool blocked=otaBusy || matterCommandPending || relayActive || lockoutRemaining(millis()) || restartAt;
    if(!blocked)otaBusy=true;
    portEXIT_CRITICAL(&commandMux);
    if(blocked){apiError(409,"Wait for current action, cooldown or maintenance");return;}
    relaysOff();stopHdd();pollFeedback(millis());pollMatterPublish(true);
    Preferences prefs;bool saved=false;
    if(prefs.begin("ipmi-network",false)) {
        saved=prefs.putBytes("settings",&proposed,sizeof(proposed))==sizeof(proposed);
        prefs.end();
    }
    if(!saved){otaBusy=false;startHdd();apiError(500,"Could not save device name; previous settings retained");return;}
    logEvent("Device name saved; restarting controller");
    server.send(200,"application/json","{\"saved\":true,\"restarting\":true}");
    restartAt=millis()+1000;
}

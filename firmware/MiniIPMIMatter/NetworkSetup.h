#pragma once
#include "SetupPage.h"
void loadNetworkSettings() {
    Preferences prefs;
    if(prefs.begin("ipmi-network",true)) {
        const size_t size=prefs.getBytesLength("settings");
        ipmi::NamedNetworkSettings saved;
        uint8_t bytes[sizeof(saved)];
        const bool found=(size==sizeof(ipmi::NetworkSettings) || size==sizeof(saved)) &&
            prefs.getBytes("settings",bytes,size)==size &&
            !ipmi::decodeNetworkRecord(bytes,size,saved,MATTER_DEVICE_NAME);
        setupRequestedAtBoot=prefs.getBool("setup-mode",false);
        if(found) {
            wifiSsid=saved.network.ssid;wifiPassword=saved.network.wifiPassword;
            webUsername=saved.network.webUsername;webPassword=saved.network.webPassword;
            deviceName=saved.deviceName;
        }
        setupPassword=prefs.getString("setup-key","");
        prefs.end();
    }
    configOk=ipmi::validWebCredentials(webUsername.c_str(),webPassword.c_str());
    wifiConfigOk=ipmi::validWifiCredentials(wifiSsid.c_str(),wifiPassword.c_str());
}
bool startSetupAccessPoint() {
    if(setupPassword.length()!=16) {
        // Start the radio before drawing the setup key from the hardware RNG.
        if(!WiFi.mode(WIFI_STA)){logEvent("Setup radio could not start");return false;}
        static const char alphabet[]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
        setupPassword="";
        for(unsigned i=0;i<16;++i)setupPassword+=alphabet[esp_random()%32];
        Preferences prefs;
        if(prefs.begin("ipmi-network",false)) {prefs.putString("setup-key",setupPassword);prefs.end();}
    }
    char suffix[9];snprintf(suffix,sizeof(suffix),"%06lX",static_cast<unsigned long>((ESP.getEfuseMac()>>24)&0xffffff));
    setupSsid=String("PC-IPMI-Setup-")+suffix;
    setupActive=WiFi.softAP(setupSsid.c_str(),setupPassword.c_str(),1,false,2);
    logEvent(setupActive?"Setup Wi-Fi active; send SETUP? over USB":"Setup Wi-Fi could not start");
    return setupActive;
}
void printSetupDiagnostic() {
    if(!setupActive){Serial.println("SETUP_INACTIVE: send SETUP to restart into setup mode; existing login retained");return;}
    Serial.printf("\nMINI_IPMI_SETUP_BEGIN\nNetwork: %s\nPassword: %s\nURL: http://%s/setup\n",setupSsid.c_str(),setupPassword.c_str(),WiFi.softAPIP().toString().c_str());
    Serial.printf("Existing dashboard login required: %s\nMINI_IPMI_SETUP_END\n",configOk?"yes":"no");
}
void requestSetupMode() {
    portENTER_CRITICAL(&commandMux);
    bool blocked=otaBusy || relayActive || matterCommandPending || lockoutRemaining(millis()) || restartAt;
    if(!blocked)otaBusy=true;
    portEXIT_CRITICAL(&commandMux);
    if(blocked) {
        Serial.println("SETUP_BUSY: wait for the current action or update");return;
    }
    relaysOff();stopHdd();
    Preferences prefs;
    if(!prefs.begin("ipmi-network",false)) {
        otaBusy=false;startHdd();Serial.println("SETUP_ERR: storage unavailable");return;
    }
    bool saved=prefs.putBool("setup-mode",true)>0;prefs.end();
    if(!saved) {
        otaBusy=false;startHdd();Serial.println("SETUP_ERR: could not save setup mode");return;
    }
    pollMatterPublish(true);restartAt=millis()+1000;
    Serial.println("SETUP_RESTARTING: reconnect Serial Monitor, then send SETUP?");
}
bool setupAccessAllowed() {
    noCache();
    if(!setupActive || server.client().localIP()!=WiFi.softAPIP()) {
        apiError(403,"Setup is available only through the controller's setup Wi-Fi");return false;
    }
    return !configOk || authorised();
}
void showSetupPage() {if(setupAccessAllowed())sendGzipHtml(server,SETUP_HTML_GZ,sizeof(SETUP_HTML_GZ));}
void saveNetworkSettings() {
    if(!setupAccessAllowed())return;
    if(!mutationHeaderOk() || server.header("X-Confirm")!="YES") {
        apiError(403,"Confirm the setup restart");return;
    }
    const char *names[]={"ssid","wifi_password","web_username","web_password","device_name"};
    ipmi::NamedNetworkSettings proposed;
    char *fields[]={proposed.network.ssid,proposed.network.wifiPassword,proposed.network.webUsername,proposed.network.webPassword,proposed.deviceName};
    const unsigned capacities[]={33,64,33,97,33};
    if(server.args()!=5){apiError(400,"Expected five setup fields including device_name");return;}
    for(unsigned i=0;i<5;++i) {
        unsigned count=0;for(int j=0;j<server.args();++j)if(server.argName(j)==names[i])++count;
        const String value=server.arg(names[i]);
        if(count!=1 || value.length()>=capacities[i] || value.length()!=strlen(value.c_str())) {
            apiError(400,"Invalid, duplicate or oversized setup field");return;
        }
        memcpy(fields[i],value.c_str(),value.length()+1);
    }
    if(const char *error=ipmi::validateNamedNetwork(proposed)){apiError(400,error);return;}
    portENTER_CRITICAL(&commandMux);
    bool blocked=otaBusy || matterCommandPending || relayActive || lockoutRemaining(millis()) || restartAt;
    if(!blocked)otaBusy=true;
    portEXIT_CRITICAL(&commandMux);
    if(blocked){apiError(409,"Wait for the current action or update");return;}
    relaysOff();stopHdd();pollFeedback(millis());pollMatterPublish(true);
    Preferences prefs;bool saved=false;
    if(prefs.begin("ipmi-network",false)) {
        saved=prefs.putBytes("settings",&proposed,sizeof(proposed))==sizeof(proposed);
        if(saved)saved=prefs.putBool("setup-mode",false)>0;
        prefs.end();
    }
    if(!saved){otaBusy=false;startHdd();apiError(500,"Could not finish saving setup; retry while connected");return;}
    logEvent("Device name, Wi-Fi and login settings saved; restarting");
    server.send(200,"application/json","{\"saved\":true,\"restarting\":true}");restartAt=millis()+1000;
}

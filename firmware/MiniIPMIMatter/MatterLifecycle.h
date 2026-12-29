#pragma once

// Changes to boot intent never erase CHIP fabric storage or other IPMI data.
// Reserve maintenance only for the actual restart, not for five minutes of
// commissioning: physical buttons, telemetry and thermal monitoring stay live.
bool reserveMatterRestart() {
    portENTER_CRITICAL(&commandMux);
    const bool blocked=otaBusy || relayActive || matterCommandPending || restartAt ||
        casePowerButton.forwarding() || thermalCutoffPhase!=ThermalCutoffPhase::Idle ||
        lockoutRemaining(millis());
    if(!blocked)otaBusy=true;
    portEXIT_CRITICAL(&commandMux);
    return !blocked;
}
void scheduleMatterRestart() {
    relaysOff();stopHdd();pollFeedback(millis());
    restartAt=millis()+1000;
}

// A credential preview is short-lived and kept in RAM until the user confirms
// the reboot. No secret appears in status polls, event logs or GET URLs.
bool matterCanPrepare() {
    return ENABLE_MATTER && !matterStarted && !matterBootPending() &&
        !setupActive && configOk && wifiConfigOk && WiFi.status()==WL_CONNECTED;
}
bool matterWebConfirmed() {
    if(!authorised())return false;
    if(!mutationHeaderOk() || server.header("X-Confirm")!="YES") {
        apiError(403,"Confirmation required");return false;
    }
    return true;
}
void prepareMatterPairing() {
    if(!matterWebConfirmed())return;
    if(!matterCanPrepare() || otaBusy || restartAt) {
        apiError(409,"Matter is already active or network setup/maintenance is in progress");return;
    }
    if(server.args()!=0){apiError(400,"Unexpected fields");return;}
    matterPreview.prepare(newMatterCredentials(),millis());
    char code[12];
    if(!ipmi::matterManualCode(matterPreview.credentials,code)) {
        matterPreview.clear();apiError(500,"Could not prepare pairing credentials");return;
    }
    char wifiQr[23],bleQr[23];
    ipmi::matterQrPayload(matterQrId,matterPreview.credentials,false,wifiQr);
    ipmi::matterQrPayload(matterQrId,matterPreview.credentials,true,bleQr);
    server.send(200,"application/json",String("{\"pairing_code\":")+jsonText(code)+
        ",\"qr_wifi\":"+jsonText(wifiQr)+",\"qr_ble\":"+jsonText(bleQr)+",\"expires_seconds\":300}");
}
void startMatterPairing() {
    if(!matterWebConfirmed())return;
    if(!matterCanPrepare()){
        apiError(409,"Matter is already active or Wi-Fi setup is incomplete");return;
    }
    if(server.args()!=2){apiError(400,"Expected pairing_code and transport");return;}
    unsigned codes=0,transports=0;
    for(int i=0;i<server.args();++i){
        if(server.argName(i)=="pairing_code")++codes;
        if(server.argName(i)=="transport")++transports;
    }
    const String code=server.arg("pairing_code"),transport=server.arg("transport");
    if(codes!=1 || transports!=1 || code.length()!=11 || strlen(code.c_str())!=11 ||
       !matterPreview.matches(code.c_str(),millis())) {
        apiError(409,"Pairing code changed or expired; prepare a new code");return;
    }
    ipmi::MatterIntent intent;
    if(transport=="wifi")intent=ipmi::MatterIntent::PairWifi;
    else if(transport=="ble") {
#if CONFIG_ENABLE_CHIPOBLE
        intent=ipmi::MatterIntent::PairBle;
#else
        apiError(400,"Bluetooth-assisted commissioning is not compiled in");return;
#endif
    } else {apiError(400,"Choose Wi-Fi or Bluetooth-assisted pairing");return;}
    if(!reserveMatterRestart()){apiError(409,"Wait for current action, cooldown or maintenance");return;}
    if(!writeMatterBoot(ipmi::matterRecord(intent,matterPreview.credentials))) {
        otaBusy=false;apiError(500,"Could not save one-shot pairing request");return;
    }
    matterPreview.clear();
    logEvent(intent==ipmi::MatterIntent::PairWifi?"Matter Wi-Fi-only pairing requested":"Matter Bluetooth-assisted pairing requested");
    server.send(202,"application/json","{\"accepted\":true,\"restarting\":true,\"timeout_seconds\":300}");
    scheduleMatterRestart();
}
bool stopMatterAndRestart() {
    if(!reserveMatterRestart())return false;
    if(!disableMatterPreference()){otaBusy=false;return false;}
    matterOperational.store(false);matterPreview.clear();
    logEvent("Matter disabled; saved fabrics retained");
    scheduleMatterRestart();return true;
}
void disableMatterWeb() {
    if(!matterWebConfirmed())return;
    if(!matterStarted && !matterStoredEnabled){apiError(409,"Matter is already disabled");return;}
    if(!stopMatterAndRestart()){apiError(409,"Cannot restart now or save Matter preference; retry");return;}
    server.send(202,"application/json","{\"accepted\":true,\"restarting\":true}");
}
void requestMatterOffSerial() {
    if(stopMatterAndRestart())Serial.println("MATTER_OFF: restarting; web interface returns with Matter disabled");
    else Serial.println("MATTER_OFF_BUSY_OR_STORAGE_ERROR: retry once safe; physical reset cancels a pairing boot");
}

void failMatterBoot(const char *reason) {
    logEvent(reason);Serial.printf("[MATTER] %s\n",reason);
    matterOperational.store(false);matterSettling=false;
    // During a timeout or loss of the last fabric, close any automatic window
    // even if a physical hold/thermal cutoff delays the safe restart.
    if(matterStarted)chip::DeviceLayer::PlatformMgr().ScheduleWork(closeMatterPairWindow,0);
    // One-shot pairing was already consumed; no additional NVS write needed.
    if(matterStoredEnabled && !disableMatterPreference()) {
        // Storage failure must not make a persistent reboot loop. Keep control
        // disabled, restore HTTP if possible; USB MATTER OFF can retry later.
        logEvent("Matter disable storage failed; use USB MATTER OFF to retry");
        matterBootIntent=ipmi::MatterIntent::Disabled;
        setupWeb();return;
    }
    matterFinishPending=true;
}

void pollMatterLifecycle(uint32_t now) {
    if(!matterBootPending())return;
    if(matterFabricLost.exchange(false)) {
        failMatterBoot("Last Matter fabric removed; restoring web-only mode");return;
    }
    if(matterFinishPending) {
        // Only failure/timeout recovery needs a reboot. Do not interrupt an
        // output pulse, held power button, thermal cutoff or maintenance.
        if(reserveMatterRestart())scheduleMatterRestart();
        return;
    }
    if(matterSettling) {
        const uint32_t remaining=matterSettleRemainingMs(now);
        if(remaining || !ipmi::matterWebHasHeadroom(ESP.getFreeHeap(),ESP.getMaxAllocHeap()) ||
           WiFi.status()!=WL_CONNECTED) {
            if(uint32_t(now-matterSettleLogAt)>=10000U) {
                matterSettleLogAt=now;
                if(remaining)Serial.printf("[MATTER] t=%lu discovery grace remaining=%lu s\n",
                    static_cast<unsigned long>(now),static_cast<unsigned long>((remaining+999U)/1000U));
                else Serial.println("[MATTER] grace complete; awaiting Wi-Fi/HTTP heap headroom (MATTER OFF or reset if needed)");
                printWebHeapDiagnostic("Matter discovery grace");
            }
            return;
        }
        // Same CHIP task, sessions, subscriptions, endpoint IDs and BLE state.
        // No relay/HDD shutdown, maintenance reservation or ESP.restart().
        if(!matterFabricConfirmed.load() || matterFabricLost.load())return;
        matterBootIntent=ipmi::MatterIntent::Enabled;
        matterBootCredentials={};
        matterSettling=false;
        matterOperationalAt=millis();
        matterOperational.store(true);
        setupWeb();
        printWebHeapDiagnostic("Matter discovery grace complete; HTTP restored in place");
        Serial.printf("[MATTER] t=%lu HTTP restored in place; Matter sessions preserved; no reboot\n",
            static_cast<unsigned long>(millis()));
        logEvent("Matter paired; web restored without reboot");
        return;
    }
    if(matterOperational.load())return;
    if(ipmi::matterExpired(now,matterBootAt)) {
        failMatterBoot("Matter five-minute startup/pairing window expired");return;
    }
    if(!matterStartAttempted) {
        // Only start the stack on a usable LAN. waitForNetwork(0) checks
        // IPv6 once without blocking the controller loop.
        if(WiFi.status()!=WL_CONNECTED || !Matter.waitForNetwork(0) || relayActive ||
           casePowerButton.forwarding() || thermalCutoffPhase!=ThermalCutoffPhase::Idle)return;
        matterStartAttempted=true;
        if(!matterInPairingBoot())matterBootCredentials=newMatterCredentials();
        setupMatter();
        if(!matterStarted){failMatterBoot("Matter could not start; restoring web-only mode");return;}
        return;
    }
    if(!matterStarted)return;
    if(matterBootIntent==ipmi::MatterIntent::Enabled &&
       matterFabricProbeDone.load() && !matterFabricConfirmed.load()) {
        failMatterBoot("No saved Matter fabric; restoring web-only mode");return;
    }
    // Only CommissioningComplete or a disarmed retained fabric enables the
    // persistent preference. A provisional fabric is not a success.
    if(!matterFabricConfirmed.load())return;
    if(matterInPairingBoot()) {
        if(!writeMatterBoot(ipmi::matterRecord(ipmi::MatterIntent::Enabled))) {
            failMatterBoot("Matter paired but enable preference could not be saved; web-only mode");return;
        }
        logEvent("Matter fabric confirmed; 60-second discovery grace");
        Serial.printf("[MATTER] t=%lu fabric confirmed; enabled saved; keeping Matter online for 60 s (HTTP off)\n",
            static_cast<unsigned long>(now));
        matterSettlingAt=matterSettleLogAt=millis();
        matterSettling=true;
        return;
    }
    // Wi-Fi-only startup releases BLE RAM asynchronously in core 3.3.12.
    // Prefer the release event, but do not strand a build which omits BLE.
    if(!matterBleReleased.load() && uint32_t(now-matterStartedAt)<5000U)return;
    printWebHeapDiagnostic("Matter paired before web startup");
    matterOperationalAt=millis();
    matterOperational.store(true);
    setupWeb();
    Serial.printf("[MATTER] t=%lu normal paired boot; HTTP restored\n",static_cast<unsigned long>(millis()));
    logEvent("Matter paired; normal web interface restored");
}

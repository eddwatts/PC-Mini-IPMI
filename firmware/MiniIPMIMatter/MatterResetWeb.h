#pragma once
// The SDK clears its Matter namespaces and radio settings, then reboots.
// ipmi-network and ipmi-pins are not erased; normal startup reloads their records.
bool matterResetPending=false;
uint32_t matterResetDue=0;
void performMatterReset(intptr_t) {Matter.decommission();}
void requestMatterReset() {
    if(!authorised())return;
    if(!mutationHeaderOk() || server.header("X-Confirm")!="YES") {
        logEvent("Matter pairing reset refused: confirmation required");
        apiError(403,"Confirm removal of all Matter pairings");return;
    }
    if(!matterStarted || setupActive) {
        logEvent("Matter pairing reset refused: stack unavailable");
        apiError(409,"Matter is unavailable; finish network setup first");return;
    }
    // BLE-only custom builds might rely on Wi-Fi stored only by Matter.
    if(!wifiConfigOk || !configOk) {
        logEvent("Matter pairing reset refused: independent Wi-Fi settings required");
        apiError(409,"Save Wi-Fi and dashboard settings before resetting Matter");return;
    }
    portENTER_CRITICAL(&commandMux);
    const bool blocked=otaBusy || matterCommandPending || relayActive || lockoutRemaining(millis()) || restartAt;
    if(!blocked)otaBusy=true;
    portEXIT_CRITICAL(&commandMux);
    if(blocked) {
        logEvent("Matter pairing reset refused: action, cooldown or maintenance");
        apiError(409,"Wait for current action, cooldown or maintenance");return;
    }
    if(!disableMatterPreference()) {
        otaBusy=false;apiError(500,"Could not clear Matter boot preference");return;
    }
    relaysOff();stopHdd();pollFeedback(millis());pollMatterPublish(true);
    logEvent("Matter pairing reset requested; all Matter controllers will be removed");
    matterResetDue=millis()+1000;matterResetPending=true;
    // Respond before the CHIP task resets its Wi-Fi state and reboots.
    server.send(202,"application/json","{\"accepted\":true,\"restarting\":true}");
}
void pollMatterReset(uint32_t now) {
    if(!matterResetPending || int32_t(now-matterResetDue)<0)return;
    matterResetPending=false;
    if(chip::DeviceLayer::PlatformMgr().ScheduleWork(performMatterReset,0)!=CHIP_NO_ERROR) {
        otaBusy=false;startHdd();
        logEvent("Matter pairing reset failed to schedule; fabric retained, Matter disabled on next boot");
    }
    // On success maintenance stays reserved until the SDK reboots the board.
}

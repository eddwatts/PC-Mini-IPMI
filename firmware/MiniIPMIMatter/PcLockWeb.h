#pragma once
// The manual PC lock uses the existing GPIO10 PSU interlock independently of
// emergency thermal cutoff. It does NOT assert that a relay is physically fitted.
// Activating the lock is permitted only after the PLED has stably indicated off.
void setManualPcLock(bool locked) {
    if(!authorised())return;
    if(!mutationHeaderOk() || server.header("X-Confirm")!="YES") {
        apiError(403,"Explicit confirmation required for PC lock changes");return;
    }
    if(server.args()!=0){apiError(400,"PC lock request takes no form parameters");return;}
    if(otaBusy || restartAt || setupActive || matterCommandPending || relayActive ||
       thermalCutoffPhase==ThermalCutoffPhase::ResetPulse ||
       thermalCutoffPhase==ThermalCutoffPhase::HoldingPower || lockoutRemaining(millis())) {
        apiError(409,"Power action or maintenance is active");return;
    }
    if(locked==manualPcLocked && !psuTripStorageFailed) {
        server.send(200,"application/json",String("{\"locked\":")+(manualPcLocked?"true":"false")+
           ",\"psu_trip\":"+(psuTripRequested()?"true":"false")+"}");
        return;
    }
    if(locked) {
        const uint32_t now=millis();pollPled(now);
        if(!ENABLE_PLED || hardwareState(now)!=ipmi::PowerState::Off ||
           telemetry.fresh(now,TELEMETRY_TIMEOUT_MS)) {
            apiError(409,"Shut the PC down normally first: stable PLED OFF and no live Windows telemetry required (sleep is not enough)");return;
        }
    }
    // Commit NVS *before* changing the output, so reboot always restores the
    // authoritative state. A failed write cannot silently unlock the PC.
    Preferences prefs;bool ok=false;
    if(prefs.begin("ipmi-thermal",false)) {
        ok=prefs.putBool("manualLock",locked)==1;
        prefs.end();
    }
    if(!ok) {
        logEvent("PC LOCK ERROR: unable to save lock state");
        apiError(500,"Could not save the PC lock; PSU output unchanged");return;
    }
    manualPcLocked=locked;
    psuTripStorageFailed=false;
    applyPsuTrip();
    logEvent(locked?"PC LOCK: engaged from web dashboard":"PC LOCK: released from web dashboard");
    server.send(200,"application/json",String("{\"locked\":")+(manualPcLocked?"true":"false")+
       ",\"psu_trip\":"+(psuTripRequested()?"true":"false")+"}");
}

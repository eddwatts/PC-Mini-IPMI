#pragma once
// Confirmed, namespace-scoped erase. No NVS partition erase, no restart,
// no edits of Wi-Fi, login, Matter, GPIO, manual lock or thermal records.
void clearPowerHistoryWeb() {
    if(!authorised())return;
    if(!mutationHeaderOk() || server.header("X-Confirm")!="YES"){
        apiError(403,"Confirm permanent removal of power history");return;
    }
    if(server.args()!=0){apiError(400,"Unexpected fields");return;}
    if(otaBusy || restartAt || relayActive || casePowerButton.forwarding() ||
       thermalCutoffPhase!=ThermalCutoffPhase::Idle || matterCommandPending){
        apiError(409,"Wait for current control action or maintenance");return;
    }
    if(!powerHistory){apiError(503,"Power history RAM unavailable; stored records untouched");return;}
    Preferences prefs;
    if(!openHistory(prefs,false)){
        apiError(500,"Could not open power history storage");return;
    }
    bool erased=prefs.clear(); // Arduino Preferences: erase_all + commit.
    prefs.end();
    if(erased && historyDedicated){
        // A failed migration may have retained original history in main NVS.
        Preferences old;
        if(old.begin("ipmi-history",true)){
            old.end();
            if(old.begin("ipmi-history",false)){erased=old.clear();old.end();}
            else erased=false;
        }
    }
    if(!erased){
        historyWriteHealthy=false;
        logEvent("Power history clear failed; logging paused");
        apiError(500,"Power history erase failed; retry before restarting");return;
    }
    powerHistory->clearRecords();
    historyWriteHealthy=historyStorageBudget();
    logEvent("Power history cleared by web administrator");
    server.send(200,"application/json",String("{\"cleared\":true,\"storage_ok\":")+
        (historyWriteHealthy?"true":"false")+"}");
}


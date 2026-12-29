#pragma once
#include <platform/CHIPDeviceConfig.h>
#include "MatterQrPayload.h"
// Arduino uses the SDK's configured VID/PID in the absence of factory data.
// A successful stack startup verifies these against the actual generated QR
// and caches the actual IDs, without starting Matter to generate the preview.
ipmi::MatterQrId matterQrId={
    CHIP_DEVICE_CONFIG_DEVICE_VENDOR_ID,CHIP_DEVICE_CONFIG_DEVICE_PRODUCT_ID
};
void loadMatterQrIdentity() {
    Preferences prefs;
    if(prefs.begin("ipmi-matter",true)){
        ipmi::MatterQrId saved{};
        if(prefs.getBytesLength("qrid")==sizeof(saved) &&
           prefs.getBytes("qrid",&saved,sizeof(saved))==sizeof(saved))matterQrId=saved;
        prefs.end();
    }
}
void verifyMatterQrIdentity(bool ble) {
    char actual[23],expected[23];
    ipmi::MatterQrId live{};
    if(!ipmi::matterQrFromUrl(Matter.getOnboardingQRCodeUrl().c_str(),actual) ||
       !ipmi::matterQrReadId(actual,live)){
        Serial.println("[MATTER] QR verification unavailable; use manual code");return;
    }
    ipmi::matterQrPayload(live,matterBootCredentials,ble,expected);
    if(strcmp(expected,actual)){
        Serial.println("[MATTER] QR payload mismatch; use manual code");return;
    }
    const bool match=live.vid==matterQrId.vid && live.pid==matterQrId.pid;
    if(!match){
        Preferences prefs;
        if(prefs.begin("ipmi-matter",false)){
            if(prefs.putBytes("qrid",&live,sizeof(live))!=sizeof(live))
                Serial.println("[MATTER] QR identity cache write failed");
            prefs.end();
        }
        matterQrId=live;
    }
    Serial.printf("[MATTER] QR verified VID=0x%04X PID=0x%04X preview=%s\n",
        unsigned(live.vid),unsigned(live.pid),match?"matched":"identity changed; use manual code this time");
}

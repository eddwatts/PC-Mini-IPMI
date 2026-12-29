#pragma once
#include "MatterLifecyclePolicy.h"

// Application boot intent is independent of CHIP's fabric storage. Absent or
// invalid NVS state is disabled. A pending pairing boot is consumed before the
// server or stack starts, so a physical reset returns to the web interface.
ipmi::MatterIntent matterBootIntent=ipmi::MatterIntent::Disabled;
ipmi::MatterCredentials matterBootCredentials{};
ipmi::MatterPairPreview matterPreview;
bool matterStoredEnabled=false;
bool webStarted=false;
bool matterStartAttempted=false;
bool matterFinishPending=false;
bool matterSettling=false;
uint32_t matterSettlingAt=0,matterSettleLogAt=0;
uint32_t matterSettleRemainingMs(uint32_t now) {
    return matterSettling?ipmi::matterSettleRemaining(now,matterSettlingAt):0;
}
uint32_t matterBootAt=0,matterStartedAt=0,matterOperationalAt=0;
std::atomic<bool> matterOperational{false},matterFabricConfirmed{false},matterFabricProbeDone{false},
                  matterFabricLost{false},matterBleReleased{false};

bool matterBootPending(){return matterBootIntent!=ipmi::MatterIntent::Disabled;}
bool matterInPairingBoot(){return ipmi::matterPairOnce(matterBootIntent);}

bool writeMatterBoot(const ipmi::MatterBootRecord &record) {
    if(!ipmi::validMatterRecord(record))return false;
    Preferences prefs;
    if(!prefs.begin("ipmi-matter",false))return false;
    const bool saved=prefs.putBytes("boot",&record,sizeof(record))==sizeof(record);
    prefs.end();
    if(saved)matterStoredEnabled=record.intent==static_cast<uint8_t>(ipmi::MatterIntent::Enabled);
    return saved;
}
bool disableMatterPreference(){return writeMatterBoot(ipmi::matterRecord(ipmi::MatterIntent::Disabled));}

void loadMatterBoot() {
    matterBootIntent=ipmi::MatterIntent::Disabled;
    matterBootCredentials={};matterStoredEnabled=false;
    if(!ENABLE_MATTER)return; // Compile-time capability, NOT the default runtime state.
    Preferences prefs;
    ipmi::MatterBootRecord saved{};
    if(!prefs.begin("ipmi-matter",false)){logEvent("Matter preference storage unavailable; disabled");return;}
    const bool found=prefs.getBytesLength("boot")==sizeof(saved) &&
        prefs.getBytes("boot",&saved,sizeof(saved))==sizeof(saved);
    prefs.end();
    if(!found || !ipmi::validMatterRecord(saved))return;
    const auto intent=static_cast<ipmi::MatterIntent>(saved.intent);
    bool cleared=true;
    if(ipmi::matterPairOnce(intent)){
        cleared=disableMatterPreference();
        if(!cleared)logEvent("Matter pairing request could not be consumed; disabled");
    }
    matterBootIntent=ipmi::consumeMatterBoot(saved,cleared);
    matterStoredEnabled=matterBootIntent==ipmi::MatterIntent::Enabled;
    if(ipmi::matterPairOnce(matterBootIntent))matterBootCredentials={saved.passcode,saved.discriminator};
    matterBootAt=millis();
}

// Called only with the normal Wi-Fi radio running; esp_random() is then
// hardware-entropy backed. Reject biased modulo tail and prohibited PINs.
ipmi::MatterCredentials newMatterCredentials() {
    uint32_t raw,pin;
    do {
        do {raw=esp_random();} while(raw>=4200000000U);
        pin=raw%100000000U;
    } while(!ipmi::validMatterPin(pin) || pin==20202021U);
    return {pin,static_cast<uint16_t>(esp_random()&0xfffU)};
}

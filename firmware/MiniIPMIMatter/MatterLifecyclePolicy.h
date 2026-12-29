#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

namespace ipmi {

constexpr uint32_t MATTER_PAIR_WINDOW_MS=300000U;
// Allow the commissioner to interview endpoints and establish subscriptions
// after CommissioningComplete, before the normal-mode reboot.
constexpr uint32_t MATTER_SETTLE_MS=60000U;
// Conservative preview guard for starting HTTP on the already-running stack.
// These are minimum current headroom, not a guarantee of future allocations.
constexpr uint32_t MATTER_WEB_MIN_HEAP=32768U;
constexpr uint32_t MATTER_WEB_MIN_BLOCK=12288U;
inline bool matterWebHasHeadroom(uint32_t heap,uint32_t largest) {
    return heap>=MATTER_WEB_MIN_HEAP && largest>=MATTER_WEB_MIN_BLOCK;
}
inline uint32_t matterSettleRemaining(uint32_t now,uint32_t started) {
    const uint32_t elapsed=now-started;
    return elapsed>=MATTER_SETTLE_MS?0:MATTER_SETTLE_MS-elapsed;
}
enum class MatterIntent : uint8_t { Disabled=0, Enabled=1, PairWifi=2, PairBle=3 };

struct MatterCredentials {
    uint32_t passcode=0;
    uint16_t discriminator=0;
};

inline bool validMatterPin(uint32_t pin) {
    if(pin==0 || pin>99999998U || pin==12345678U || pin==87654321U)return false;
    for(uint32_t digit=1;digit<=9;++digit)if(pin==digit*11111111U)return false;
    return true;
}
inline bool validMatterCredentials(MatterCredentials c) {
    return validMatterPin(c.passcode) && c.discriminator<=4095;
}
inline bool matterPairOnce(MatterIntent m) {
    return m==MatterIntent::PairWifi || m==MatterIntent::PairBle;
}
inline bool matterExpired(uint32_t now,uint32_t started) {
    return uint32_t(now-started)>=MATTER_PAIR_WINDOW_MS;
}

// One NVS record: requesting pairing never leaves an enabled flag behind.
// Explicitly version the layout; no changes to any existing IPMI record.
struct MatterBootRecord {
    uint32_t magic=0x49504d31U;
    uint32_t passcode=0;
    uint16_t discriminator=0;
    uint8_t intent=0;
    uint8_t reserved=0;
};
static_assert(sizeof(MatterBootRecord)==12,"Matter record layout changed");
inline MatterBootRecord matterRecord(MatterIntent intent,MatterCredentials c={}) {
    MatterBootRecord r;r.intent=static_cast<uint8_t>(intent);
    if(matterPairOnce(intent)){r.passcode=c.passcode;r.discriminator=c.discriminator;}
    return r;
}
inline bool validMatterRecord(const MatterBootRecord &r) {
    if(r.magic!=0x49504d31U || r.reserved || r.intent>static_cast<uint8_t>(MatterIntent::PairBle))return false;
    const auto mode=static_cast<MatterIntent>(r.intent);
    return matterPairOnce(mode)?validMatterCredentials({r.passcode,r.discriminator}):
           r.passcode==0 && r.discriminator==0;
}

// Standard 11-digit Matter manual pairing code (standard flow, no VID/PID).
// Verhoeff's check digit uses the dihedral group D5 and the digit permutation.
// The algorithm is fixed-size and does not initialise the Matter stack.
inline uint8_t verhoeffMultiply(uint8_t a,uint8_t b) {
    if(a<5)return b<5?(a+b)%5:5+(a+b-5)%5;
    return b<5?5+(a-b)%5:(a+5-b)%5;
}
inline uint8_t matterCheckDigit(const char *digits,size_t count) {
    constexpr uint8_t perm[10]={1,5,7,6,2,8,3,0,9,4};
    uint8_t c=0;
    for(size_t i=0;i<count;++i) {
        unsigned p=static_cast<unsigned>(digits[count-1-i]-'0');
        for(unsigned n=0;n<(i+1)%8;++n)p=perm[p];
        c=verhoeffMultiply(c,static_cast<uint8_t>(p));
    }
    return c<5?(5-c)%5:c;
}
inline bool matterManualCode(MatterCredentials c,char (&out)[12]) {
    out[0]='\0';
    if(!validMatterCredentials(c))return false;
    const unsigned first=c.discriminator>>10;
    const unsigned second=((c.discriminator>>8)&3U)<<14 | (c.passcode&0x3fffU);
    const unsigned third=c.passcode>>14;
    // Values are bounded by 3 / 65535 / 6103 respectively.
    if(snprintf(out,sizeof(out),"%u%05u%04u",first,second,third)!=10)return false;
    out[10]=char('0'+matterCheckDigit(out,10));out[11]='\0';
    return true;
}

// Only a fresh preview can arm a commissioning boot; stale tabs must
// prepare a new code. Pairing requests are single-use even across reset.
struct MatterPairPreview {
    MatterCredentials credentials{};
    uint32_t preparedAt=0;
    bool ready=false;
    void prepare(MatterCredentials value,uint32_t now) {
        credentials=value;preparedAt=now;ready=validMatterCredentials(value);
    }
    bool valid(uint32_t now)const{return ready && !matterExpired(now,preparedAt);}
    bool matches(const char *code,uint32_t now)const {
        char expected[12];
        return code && valid(now) && matterManualCode(credentials,expected) && strcmp(expected,code)==0;
    }
    void clear(){credentials={};preparedAt=0;ready=false;}
};

// Used both by the startup code and host tests. A one-shot request is usable
// only when its replacement with a disabled record was committed first.
inline MatterIntent consumeMatterBoot(const MatterBootRecord &record,bool clearedOneShot) {
    if(!validMatterRecord(record))return MatterIntent::Disabled;
    const auto intent=static_cast<MatterIntent>(record.intent);
    if(matterPairOnce(intent) && !clearedOneShot)return MatterIntent::Disabled;
    return intent;
}
}

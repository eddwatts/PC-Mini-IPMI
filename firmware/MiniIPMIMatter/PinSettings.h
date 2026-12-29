#pragma once
#include <stdint.h>
#include <string.h>
namespace ipmi {
enum class BoardProfile : uint8_t { Zero=0, SuperMini=1, Custom=2, RevMN=3 };
// Versioned fixed-size record. Preferences/NVS provides atomic blob replacement.
struct LegacyPinSettings {
    uint32_t magic=0x49504d31;
    uint8_t profile=0, power=4, reset=5, pled=6, hdd=7, rgb=21;
    uint8_t rgbEnabled=1, brightness=16, rgbOrder=0;
    uint8_t reserved[3]={};
};
struct PreviousPinSettings {
    uint32_t magic=0x49504d32;
    uint8_t profile=0, power=4, reset=5, pled=6, hdd=7, rgb=21;
    uint8_t rgbEnabled=1, brightness=16, rgbOrder=0;
    uint8_t externalRgb=8,externalRgbEnabled=0,externalBrightness=16,externalRgbOrder=0;
    uint8_t reserved[3]={};
};
// Exact preview.6 (IPM3) layout, including its formerly reserved byte.
struct Preview6PinSettings {
    uint32_t magic=0x49504d33;
    uint8_t profile=0, power=4, reset=5, pled=6, hdd=7, rgb=21;
    uint8_t rgbEnabled=1, brightness=16, rgbOrder=0;
    uint8_t externalRgb=8,externalRgbEnabled=0,externalBrightness=16,externalRgbOrder=0;
    uint8_t externalOffBrightness=2,casePled=0,reserved[1]={};
};
struct PinSettings {
    uint32_t magic=0x49504d34;
    uint8_t profile=0, power=4, reset=5, pled=6, hdd=7, rgb=21;
    // Deprecated bytes retained for older NVS records; neither flag gates output.
    uint8_t rgbEnabled=1, brightness=16, rgbOrder=0;
    uint8_t externalRgb=8,externalRgbEnabled=0,externalBrightness=16,externalRgbOrder=0;
    uint8_t externalOffBrightness=2;
    uint8_t casePled=0; // 0=not wired; ordinary 2-wire case LED driver GPIO.
    uint8_t casePower=11; // 0=disabled; isolated active-LOW switch input.
};
static_assert(sizeof(LegacyPinSettings)==16,"Keep old pin record layout for upgrades");
static_assert(sizeof(PreviousPinSettings)==20,"Keep v2 pin record layout for upgrades");
static_assert(sizeof(Preview6PinSettings)==20,"Keep preview.6 layout for upgrades");
static_assert(sizeof(PinSettings)==20,"Update record version when layout changes");
inline PinSettings preset(BoardProfile profile) {
    PinSettings s;s.profile=uint8_t(profile);
    if(profile==BoardProfile::SuperMini)s.rgb=48;
    if(profile==BoardProfile::RevMN)s.casePled=9;
    return s;
}
inline bool safeS3Pin(unsigned pin) {
    return pin==1 || pin==2 || (pin>=4 && pin<=18) || pin==21 ||
           (pin>=38 && pin<=42) || pin==47 || pin==48;
}
inline bool externalPin(unsigned pin,unsigned profile) {
    if(!safeS3Pin(pin))return false;
    // Conservative common header subset for the named tiny-board presets.
    // Custom permits other safe S3 pins; the user must verify physical exposure.
    if(profile!=uint8_t(BoardProfile::Custom))return pin<=18;
    return true;
}
inline bool outputOrSenseUses(const PinSettings &s,unsigned gpio) {
    const unsigned used[]={s.power,s.reset,s.pled,s.hdd,s.rgb,s.externalRgb,s.casePled};
    for(unsigned pin:used)if(pin==gpio)return true;
    return false;
}
inline void restoreLegacyCaseInput(PinSettings &s) {
    // Earlier firmware used GPIO11 unless it conflicted with an existing assignment.
    // Preserve that effective behaviour instead of rejecting an old saved map.
    s.casePower=outputOrSenseUses(s,11)?0:11;
}
inline const char *validatePins(const PinSettings &s) {
    if(s.magic!=0x49504d34 || s.profile>3 || s.rgbOrder>1 ||
       s.externalRgbOrder>1 || s.externalBrightness>64 || s.externalOffBrightness>64)
        return "Invalid settings record";
    // GPIO10 is hardwired to the active-HIGH PSU trip header on the Rev L carrier.
    // Never let a remapped switch/LED input drive that safety output accidentally.
    if(s.rgb==10 || s.externalRgb==10 || s.casePled==10)
        return "GPIO10 is reserved for PSU emergency trip";
    const unsigned pins[]={s.power,s.reset,s.pled,s.hdd};
    for(unsigned i=0;i<4;++i) {
        if(pins[i]==10)return "GPIO10 is reserved for PSU emergency trip";
        if(!externalPin(pins[i],s.profile))return "Select an allowed GPIO exposed on your board";
        for(unsigned j=0;j<i;++j)if(pins[i]==pins[j])return "Power, reset, PLED and HDD pins must differ";
        if(pins[i]==s.rgb)return "RGB LED pin conflicts with another function";
        if(pins[i]==s.externalRgb)return "External LED pin conflicts with another function";
        if(((s.profile==0 || s.profile==3) && pins[i]==21) || (s.profile==1 && pins[i]==48))return "This pin is connected to the onboard RGB LED";
    }
    if(!safeS3Pin(s.rgb))return "Invalid RGB GPIO";
    if(!externalPin(s.externalRgb,s.profile))return "Select an allowed external LED GPIO exposed on your board";
    if(s.externalRgb==s.rgb)return "External LED must use a different pin from the onboard RGB LED";
    if(s.casePled) {
        if(!externalPin(s.casePled,s.profile))return "Select a valid ordinary case LED GPIO";
        if(s.casePled==s.rgb || s.casePled==s.externalRgb ||
           s.casePled==s.power || s.casePled==s.reset ||
           s.casePled==s.pled || s.casePled==s.hdd)
            return "Ordinary case LED GPIO conflicts with another function";
    }
    if(s.casePower) {
        if(s.casePower==10 || !externalPin(s.casePower,s.profile))
            return "Select an allowed case power switch GPIO (GPIO10 is reserved)";
        if(outputOrSenseUses(s,s.casePower))return "Case power switch GPIO conflicts with another function";
    }
    return nullptr;
}
inline const char *decodePinRecord(const void *data,size_t size,PinSettings &out) {
    PinSettings candidate;
    if(!data || size<sizeof(uint32_t))return "Unrecognised pin record";
    uint32_t magic;memcpy(&magic,data,sizeof(magic));
    if(size==sizeof(LegacyPinSettings) && magic==0x49504d31) {
        LegacyPinSettings old;memcpy(&old,data,size);
        if(old.profile>2 || old.reserved[0] || old.reserved[1] || old.reserved[2])return "Invalid old pin record";
        candidate.profile=old.profile;candidate.power=old.power;candidate.reset=old.reset;
        candidate.pled=old.pled;candidate.hdd=old.hdd;candidate.rgb=old.rgb;
        candidate.rgbEnabled=old.rgbEnabled;candidate.brightness=old.brightness;candidate.rgbOrder=old.rgbOrder;
        restoreLegacyCaseInput(candidate);
    } else if(size==sizeof(PreviousPinSettings) && magic==0x49504d32) {
        PreviousPinSettings old;memcpy(&old,data,size);
        if(old.profile>2 || old.reserved[0] || old.reserved[1] || old.reserved[2])return "Invalid v2 pin record";
        candidate.profile=old.profile;candidate.power=old.power;candidate.reset=old.reset;
        candidate.pled=old.pled;candidate.hdd=old.hdd;candidate.rgb=old.rgb;
        candidate.rgbEnabled=old.rgbEnabled;candidate.brightness=old.brightness;candidate.rgbOrder=old.rgbOrder;
        candidate.externalRgb=old.externalRgb;candidate.externalRgbEnabled=old.externalRgbEnabled;
        candidate.externalBrightness=old.externalBrightness;candidate.externalRgbOrder=old.externalRgbOrder;
        restoreLegacyCaseInput(candidate);
    } else if(size==sizeof(Preview6PinSettings) && magic==0x49504d33) {
        Preview6PinSettings old;memcpy(&old,data,size);
        if(old.profile>2 || old.reserved[0])return "Invalid preview.6 pin record";
        // All fields through casePled retain their byte offsets; copy explicitly.
        candidate.profile=old.profile;candidate.power=old.power;candidate.reset=old.reset;
        candidate.pled=old.pled;candidate.hdd=old.hdd;candidate.rgb=old.rgb;
        candidate.rgbEnabled=old.rgbEnabled;candidate.brightness=old.brightness;candidate.rgbOrder=old.rgbOrder;
        candidate.externalRgb=old.externalRgb;candidate.externalRgbEnabled=old.externalRgbEnabled;
        candidate.externalBrightness=old.externalBrightness;candidate.externalRgbOrder=old.externalRgbOrder;
        candidate.externalOffBrightness=old.externalOffBrightness;candidate.casePled=old.casePled;
        restoreLegacyCaseInput(candidate);
    } else if(size==sizeof(PinSettings) && magic==0x49504d34)memcpy(&candidate,data,size);
    else return "Unrecognised pin record";
    if(const char *error=validatePins(candidate))return error;
    out=candidate;return nullptr;
}
inline bool parseSetting(const char *text,uint8_t &result) {
    if(!text || !*text)return false;
    unsigned value=0;
    for(const char *p=text;*p;++p) {
        if(*p<'0' || *p>'9')return false;
        value=value*10+unsigned(*p-'0');
        if(value>255)return false;
    }
    result=uint8_t(value);return true;
}
inline uint32_t pinMaskLow(unsigned pin){return pin<32?uint32_t(1)<<pin:0;}
inline uint32_t pinMaskHigh(unsigned pin){return pin>=32 && pin<49?uint32_t(1)<<(pin-32):0;}
}

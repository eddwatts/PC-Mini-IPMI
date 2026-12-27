#pragma once
#include "NetworkSettings.h"
namespace ipmi {
inline const char *validateDeviceName(const char *name) {
    const size_t len=strnlen(name,33);
    if(!len || len>32)return "Device name must contain 1-32 UTF-8 bytes";
    if(name[0]==' ' || name[len-1]==' ')return "Remove spaces at the start or end of the device name";
    for(size_t i=0;i<len;) {
        uint32_t cp=static_cast<unsigned char>(name[i++]);unsigned more=0;uint32_t minimum=0;
        if(cp>=0xc2 && cp<=0xdf){cp&=0x1f;more=1;minimum=0x80;}
        else if(cp>=0xe0 && cp<=0xef){cp&=0x0f;more=2;minimum=0x800;}
        else if(cp>=0xf0 && cp<=0xf4){cp&=0x07;more=3;minimum=0x10000;}
        else if(cp>=0x80)return "Device name must be valid UTF-8";
        if(i+more>len)return "Device name must be valid UTF-8";
        for(unsigned j=0;j<more;++j){const unsigned c=static_cast<unsigned char>(name[i++]);if((c&0xc0)!=0x80)return "Device name must be valid UTF-8";cp=(cp<<6)|(c&0x3f);}
        if(cp<minimum || cp>0x10ffff || (cp>=0xd800 && cp<=0xdfff))return "Device name must be valid UTF-8";
        if(cp<0x20 || (cp>=0x7f && cp<=0x9f))return "Device name cannot contain control characters";
    }
    return nullptr;
}
struct NamedNetworkSettings {
    uint32_t magic=0x49504e32;
    NetworkSettings network;
    char deviceName[33]="Gaming PC";
    uint8_t reserved[3]={};
};
static_assert(sizeof(NamedNetworkSettings)==272,"Update version when the record layout changes");
inline const char *validateNamedNetwork(const NamedNetworkSettings &n) {
    if(n.magic!=0x49504e32 || n.reserved[0] || n.reserved[1] || n.reserved[2] ||
       !terminated(n.deviceName,sizeof(n.deviceName)))return "Invalid saved device/network record";
    if(const char *error=validateNetwork(n.network))return error;
    return validateDeviceName(n.deviceName);
}
inline const char *decodeNetworkRecord(const void *data,size_t size,NamedNetworkSettings &out,const char *defaultName) {
    NamedNetworkSettings candidate;
    if(size==sizeof(NetworkSettings)) {
        memcpy(&candidate.network,data,size);
        if(validateDeviceName(defaultName))return "Invalid default device name";
        memcpy(candidate.deviceName,defaultName,strlen(defaultName)+1);
    } else if(size==sizeof(NamedNetworkSettings))memcpy(&candidate,data,size);
    else return "Unrecognised saved network record";
    if(const char *error=validateNamedNetwork(candidate))return error;
    out=candidate;return nullptr;
}
inline const char *packNetworkRecord(NamedNetworkSettings &out,const char *ssid,const char *wifi,
                                    const char *username,const char *password,const char *name) {
    NamedNetworkSettings candidate;
    char *fields[]={candidate.network.ssid,candidate.network.wifiPassword,candidate.network.webUsername,candidate.network.webPassword,candidate.deviceName};
    const char *values[]={ssid,wifi,username,password,name};
    const size_t caps[]={33,64,33,97,33};
    for(unsigned i=0;i<5;++i){const size_t len=strnlen(values[i],caps[i]);if(len>=caps[i])return "Device or network details are too long";memcpy(fields[i],values[i],len+1);}
    if(const char *error=validateNamedNetwork(candidate))return error;
    out=candidate;return nullptr;
}
}

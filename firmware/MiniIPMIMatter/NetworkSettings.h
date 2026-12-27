#pragma once
#include <stdint.h>
#include <string.h>
namespace ipmi {
struct NetworkSettings {
    uint32_t magic=0x49504e31;
    char ssid[33]={},wifiPassword[64]={},webUsername[33]={},webPassword[97]={};
    uint8_t reserved[1]={};
};
static_assert(sizeof(NetworkSettings)==232,"Update the record magic when layout changes");
inline bool terminated(const char *p,unsigned size){return memchr(p,0,size)!=nullptr;}
inline const char *validateNetwork(const NetworkSettings &n) {
    if(n.magic!=0x49504e31 || n.reserved[0] || !terminated(n.ssid,sizeof(n.ssid)) ||
       !terminated(n.wifiPassword,sizeof(n.wifiPassword)) || !terminated(n.webUsername,sizeof(n.webUsername)) ||
       !terminated(n.webPassword,sizeof(n.webPassword)))return "Invalid saved network record";
    const unsigned ssidLength=strlen(n.ssid),wifiLength=strlen(n.wifiPassword),
        userLength=strlen(n.webUsername),passwordLength=strlen(n.webPassword);
    if(!ssidLength || ssidLength>32)return "Wi-Fi name must contain 1-32 bytes";
    if(wifiLength && (wifiLength<8 || wifiLength>63))return "Wi-Fi password must be empty or 8-63 characters";
    if(!userLength || userLength>32)return "Login name must contain 1-32 characters";
    if(passwordLength<12 || passwordLength>96)return "Dashboard password must contain 12-96 characters";
    for(const char *p=n.webUsername;*p;++p)if(*p<33 || *p>126 || *p==':')return "Use a login name without spaces or colons";
    for(const char *p=n.webPassword;*p;++p)if(*p<32 || *p>126)return "Use printable characters for the dashboard password";
    if(!strcmp(n.ssid,"CHANGE_ME") || !strcmp(n.wifiPassword,"CHANGE_ME") || !strcmp(n.webPassword,"CHANGE_ME"))return "Replace placeholder credentials";
    return nullptr;
}
}

#pragma once
#include <string.h>
namespace ipmi {
inline bool validWifiCredentials(const char *ssid,const char *password) {
    return strcmp(ssid,"CHANGE_ME") && strlen(ssid)>0 && strcmp(password,"CHANGE_ME");
}
inline bool validWebCredentials(const char *username,const char *password) {
    return strcmp(password,"CHANGE_ME") && strlen(username)>0 && strlen(password)>=12;
}
}

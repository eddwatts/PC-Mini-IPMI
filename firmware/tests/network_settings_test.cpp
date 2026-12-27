#include <cassert>
#include <cstdio>
#include <cstring>
#include "../MiniIPMIMatter/NetworkSettings.h"
using namespace ipmi;
NetworkSettings valid() {
    NetworkSettings n;strcpy(n.ssid,"Home WiFi");strcpy(n.wifiPassword,"12345678");
    strcpy(n.webUsername,"admin");strcpy(n.webPassword,"Long dashboard password");return n;
}
int main() {
    auto n=valid();assert(!validateNetwork(n));
    n.wifiPassword[0]=0;assert(!validateNetwork(n));
    n=valid();strcpy(n.wifiPassword,"short");assert(validateNetwork(n));
    n=valid();strcpy(n.webUsername,"user:name");assert(validateNetwork(n));
    n=valid();strcpy(n.webUsername,"user name");assert(validateNetwork(n));
    n=valid();strcpy(n.webPassword,"tiny");assert(validateNetwork(n));
    n=valid();strcpy(n.ssid,"");assert(validateNetwork(n));
    n=valid();n.magic=0;assert(validateNetwork(n));
    n=valid();memset(n.ssid,'x',sizeof(n.ssid));assert(validateNetwork(n));
    n=valid();memset(n.webPassword,'x',sizeof(n.webPassword));assert(validateNetwork(n));
    n=valid();strcpy(n.wifiPassword,"CHANGE_ME");assert(validateNetwork(n));
    n=valid();n.webPassword[1]='\n';assert(validateNetwork(n));
    n=valid();n.reserved[0]=1;assert(validateNetwork(n));
    puts("PASS: setup credential lengths, open Wi-Fi, forbidden login characters and corrupt saved records");
}

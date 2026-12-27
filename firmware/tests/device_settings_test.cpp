#include <cassert>
#include <cstdio>
#include <string>
#include "../MiniIPMIMatter/DeviceSettings.h"
int main(){
 using namespace ipmi;
 assert(!validateDeviceName("Edd Gaming PC"));assert(!validateDeviceName("Büro PC"));assert(!validateDeviceName("Ed’s PC"));
 assert(!validateDeviceName(std::string(32,'A').c_str()));assert(validateDeviceName(std::string(33,'A').c_str()));
 for(const char *s:{""," "," PC","PC ","PC\nName","PC\tName","\x7f","\xc2\x80","\xc0\xaf","\xe0\x80\xaf","\xed\xa0\x80","\xf4\x90\x80\x80","\xf5\x80\x80\x80","\xe2\x82","\x80"})assert(validateDeviceName(s));
 NamedNetworkSettings named;
 assert(!packNetworkRecord(named,"Home WiFi","12345678","admin","long secure password","Edd Gaming PC"));
 NetworkSettings legacy=named.network;
 NamedNetworkSettings decoded;
 assert(!decodeNetworkRecord(&legacy,sizeof(legacy),decoded,"Gaming PC"));
 assert(!strcmp(decoded.deviceName,"Gaming PC"));assert(!memcmp(&decoded.network,&legacy,sizeof(legacy)));
 assert(!decodeNetworkRecord(&named,sizeof(named),decoded,"Other default"));
 assert(!strcmp(decoded.deviceName,"Edd Gaming PC"));assert(!memcmp(&decoded.network,&legacy,sizeof(legacy)));
 auto bad=named;bad.magic=1;assert(decodeNetworkRecord(&bad,sizeof(bad),decoded,"Gaming PC"));
 bad=named;bad.reserved[1]=1;assert(validateNamedNetwork(bad));
 bad=named;memset(bad.deviceName,'A',sizeof(bad.deviceName));assert(validateNamedNetwork(bad));
 bad=named;bad.network.reserved[0]=1;assert(validateNamedNetwork(bad));
 auto invalid=legacy;invalid.magic=1;assert(decodeNetworkRecord(&invalid,sizeof(invalid),decoded,"Gaming PC"));
 assert(decodeNetworkRecord(&named,sizeof(named)-1,decoded,"Gaming PC"));
 assert(decodeNetworkRecord(&legacy,sizeof(legacy),decoded," "));
 assert(packNetworkRecord(decoded,std::string(33,'A').c_str(),"12345678","admin","long secure password","Edd PC"));
 assert(packNetworkRecord(decoded,"Home WiFi","short","admin","long secure password","Edd PC"));
 assert(packNetworkRecord(decoded,"Home WiFi","12345678","admin","long secure password"," Edd PC"));
 puts("PASS: UTF-8 names, byte limits, controls/corrupt input, legacy migration, named record validation and preservation of credentials");
}

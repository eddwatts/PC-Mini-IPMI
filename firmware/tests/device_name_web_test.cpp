#include <cassert>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <map>
#include <cstdio>
#include "../MiniIPMIMatter/DeviceSettings.h"
using String=std::string;
#define portENTER_CRITICAL(x) ((void)(x))
#define portEXIT_CRITICAL(x) ((void)(x))
bool loggedIn=true,headers=true,setupActive=false,configOk=true,wifiConfigOk=true,setupAllowed=true;
bool otaBusy=false,matterCommandPending=false,relayActive=false;
uint32_t restartAt=0,cooldown=0;
int commandMux=0;unsigned releases=0,stops=0,starts=0,publishes=0,logs=0;
String deviceName="Gaming PC",wifiSsid="Home WiFi",wifiPassword="12345678",webUsername="admin",webPassword="long secure password";
uint32_t millis(){return 100;}
uint32_t lockoutRemaining(uint32_t){return cooldown;}
bool authorised(){return loggedIn;}
bool setupAccessAllowed(){return setupAllowed;}
bool mutationHeaderOk(){return headers;}
void logEvent(const char *){++logs;}
void relaysOff(){++releases;}void stopHdd(){++stops;}void startHdd(){++starts;}
void pollFeedback(uint32_t){}void pollMatterPublish(bool){++publishes;}
String jsonText(const char *s){return String("\"")+s+"\"";}
struct Server {std::vector<std::pair<String,String>> fields={{"device_name","Edd Gaming PC"}};String confirm="YES",body;int code=0;
 int args(){return int(fields.size());}String argName(int i){return fields.at(i).first;}String arg(const char *key){for(const auto &f:fields)if(f.first==key)return f.second;return "";}
 String header(const char *){return confirm;}void send(int c,const char *,String b){code=c;body=b;}
} server;
void apiError(int c,const char *s){server.code=c;server.body=s;}
std::map<String,std::map<String,std::vector<uint8_t>>> storage;
bool storageOpen=true,storageWrite=true;unsigned writes=0;
struct Preferences {String ns;bool begin(const char *n,bool){ns=n;return storageOpen;}size_t putBytes(const char *key,const void *data,size_t size){++writes;if(!storageWrite)return 0;const auto *p=static_cast<const uint8_t*>(data);storage[ns][key]={p,p+size};return size;}void end(){}};
#include "../MiniIPMIMatter/DeviceNameWeb.h"
void defaults(){loggedIn=headers=configOk=wifiConfigOk=setupAllowed=storageOpen=storageWrite=true;setupActive=otaBusy=matterCommandPending=relayActive=false;restartAt=cooldown=0;releases=stops=starts=publishes=logs=writes=0;server=Server{};storage.clear();storage["ipmi-network"]["setup-key"]={1,2,3};storage["ipmi-network"]["setup-mode"]={0};storage["ipmi-pins"]["settings"]={4,5,6,7};deviceName="Gaming PC";}
int main(){
 defaults();loggedIn=false;saveDeviceName();assert(writes==0&&!otaBusy);sendDeviceName();assert(server.code==0);
 defaults();sendDeviceName();assert(server.body=="{\"device_name\":\"Gaming PC\"}");
 defaults();setupActive=true;loggedIn=false;sendDeviceName();assert(server.code==200);setupAllowed=false;server.code=0;sendDeviceName();assert(server.code==0);
 defaults();headers=false;saveDeviceName();assert(server.code==403&&writes==0);
 defaults();server.confirm="NO";saveDeviceName();assert(server.code==403&&writes==0);
 for(unsigned flag=0;flag<8;++flag){defaults();switch(flag){case 0:setupActive=true;break;case 1:configOk=false;break;case 2:wifiConfigOk=false;break;case 3:otaBusy=true;break;case 4:matterCommandPending=true;break;case 5:relayActive=true;break;case 6:cooldown=1;break;default:restartAt=1;}saveDeviceName();assert(server.code==409&&writes==0&&releases==0);}
 defaults();server.fields.push_back({"device_name","other"});saveDeviceName();assert(server.code==400&&writes==0);
 defaults();server.fields[0].first="wrong";saveDeviceName();assert(server.code==400&&writes==0);
 defaults();server.fields[0].second=String("PC\0hidden",9);saveDeviceName();assert(server.code==400&&writes==0);
 defaults();server.fields[0].second=" Edd PC";saveDeviceName();assert(server.code==400&&writes==0);
 defaults();storageWrite=false;saveDeviceName();assert(server.code==500&&!otaBusy&&starts==1&&restartAt==0&&deviceName=="Gaming PC");
 defaults();storageOpen=false;saveDeviceName();assert(server.code==500&&writes==0&&!otaBusy&&starts==1);
 defaults();const auto pins=storage["ipmi-pins"];saveDeviceName();assert(server.code==200&&writes==1&&otaBusy&&restartAt==1100&&releases==1&&stops==1&&publishes==1);assert(deviceName=="Gaming PC");assert(storage["ipmi-pins"]==pins&&storage["ipmi-network"]["setup-key"]==std::vector<uint8_t>({1,2,3}));
 ipmi::NamedNetworkSettings decoded;const auto &bytes=storage["ipmi-network"]["settings"];assert(!ipmi::decodeNetworkRecord(bytes.data(),bytes.size(),decoded,"Gaming PC"));assert(!strcmp(decoded.deviceName,"Edd Gaming PC")&&!strcmp(decoded.network.ssid,wifiSsid.c_str())&&!strcmp(decoded.network.webPassword,webPassword.c_str()));
 saveDeviceName();assert(server.code==409&&writes==1);
 puts("PASS: actual name handler auth, confirmation, setup/maintenance/field guards, storage failure, credential/other-key retention and restart-only activation");
}

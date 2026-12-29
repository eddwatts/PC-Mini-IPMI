#include <cassert>
#include <string>
#include <vector>
#include <cstdio>
#include <cstring>
#include "../MiniIPMIMatter/PinSettings.h"
#include "../MiniIPMIMatter/ThermalProtection.h"
#include "../MiniIPMIMatter/FeedbackPolicy.h"
#include "../MiniIPMIMatter/Telemetry.h"
struct String:std::string {using std::string::string;using std::string::operator=;String(const std::string &s):std::string(s){}String(unsigned n):std::string(std::to_string(n)){}};
#define portENTER_CRITICAL(x) ((void)(x))
#define portEXIT_CRITICAL(x) ((void)(x))
ipmi::PinSettings pinConfig;
ipmi::ThermalSettings thermalConfig;
bool thermalLatched=false;
ipmi::Telemetry telemetry;
constexpr uint32_t TELEMETRY_TIMEOUT_MS=5000;
ipmi::PowerState hardwareState(uint32_t){return ipmi::PowerState::On;}
ipmi::FeedbackStatus currentFeedback(uint32_t){return {ipmi::FeedbackState::Telemetry,{0,255,0},false};}
enum {LED_COLOR_ORDER_RGB=1,LED_COLOR_ORDER_GRB=0};
std::vector<uint8_t> pixelPins;
void rgbLedWriteOrdered(uint8_t pin,int,uint8_t,uint8_t,uint8_t){pixelPins.push_back(pin);}
bool loggedIn=true,headers=true,otaBusy=false,matterCommandPending=false,relayActive=false,clearFeedbackOnRestart=false;
constexpr bool ENABLE_POWER_CONTROL=false;
constexpr bool ENABLE_CASE_POWER_INPUT=true;
bool freshInstall=false,pinNamespace=true;
bool freshPinInstallation(){return freshInstall&&!pinNamespace;}

int commandMux=0;uint32_t restartAt=0,cooldown=0;unsigned releases=0,starts=0,stops=0,writes=0;
uint32_t millis(){return 100;}uint32_t lockoutRemaining(uint32_t){return cooldown;}
bool authorised(){return loggedIn;}bool mutationHeaderOk(){return headers;}
void relaysOff(){++releases;}void startHdd(){++starts;}void stopHdd(){++stops;}void pollMatterPublish(bool){}void logEvent(const char *){}
String jsonText(const char *s){return String("\"")+s+"\"";}
struct Server {std::vector<std::pair<String,String>> fields={{"profile","0"},{"power","4"},{"reset","5"},{"pled","6"},{"hdd","7"},{"rgb","21"},{"rgb_order","0"},{"external_rgb","8"},{"external_rgb_order","1"},{"case_pled_out","9"},{"on_brightness","32"},{"off_brightness","2"},{"case_power_in","11"}};String confirm="YES",body;int code=0;
 int args(){return int(fields.size());}String argName(int i){return fields.at(i).first;}String arg(const char *key){for(const auto &p:fields)if(p.first==key)return p.second;return "";}
 String header(const char *){return confirm;}void send(int c,const char *,String b){code=c;body=b;}
} server;
void apiError(int c,const char *s){server.code=c;server.body=s;}
std::vector<uint8_t> pinBlob;bool storageOpen=true,storageWrite=true;
struct Preferences {bool begin(const char *name,bool ro){assert(!strcmp(name,"ipmi-pins"));if(!storageOpen)return false;if(ro&&!pinNamespace)return false;pinNamespace=true;return true;}size_t getBytesLength(const char *){return pinBlob.size();}size_t getBytes(const char *,void *out,size_t size){if(size!=pinBlob.size())return 0;memcpy(out,pinBlob.data(),size);return size;}size_t putBytes(const char *,const void *data,size_t size){++writes;if(!storageWrite)return 0;auto p=static_cast<const uint8_t*>(data);pinBlob={p,p+size};return size;}void end(){}};
constexpr bool ENABLE_PLED=true;
bool pledRaw=false;
enum {HIGH=1,LOW=0};
void digitalWrite(uint8_t,int){}
#include "../MiniIPMIMatter/SettingsWeb.h"
void defaults(){pinConfig=ipmi::PinSettings{};thermalConfig=ipmi::ThermalSettings{};loggedIn=headers=storageOpen=storageWrite=true;otaBusy=matterCommandPending=relayActive=clearFeedbackOnRestart=false;restartAt=cooldown=0;releases=starts=stops=writes=0;server=Server{};pinBlob.clear();pinNamespace=true;freshInstall=false;pixelPins.clear();previousFeedback=0xffffffff;}
int main(){
 defaults();loggedIn=false;saveSettings();assert(writes==0&&releases==0);
 defaults();headers=false;saveSettings();assert(server.code==403&&writes==0);
 defaults();server.confirm="NO";saveSettings();assert(server.code==403&&writes==0);
 defaults();server.fields.pop_back();saveSettings();assert(server.code==400&&writes==0);
 defaults();server.fields.back().first="profile";saveSettings();assert(server.code==400&&writes==0);
 defaults();server.fields[7].second="4";saveSettings();assert(server.code==400&&writes==0);
 defaults();server.fields[10].second="65";saveSettings();assert(server.code==400&&writes==0);
 defaults();server.fields[0].second="2";server.fields[1].second="11";saveSettings();assert(server.code==400&&writes==0);
 for(unsigned f=0;f<5;++f){defaults();switch(f){case 0:otaBusy=true;break;case 1:matterCommandPending=true;break;case 2:relayActive=true;break;case 3:cooldown=1;break;default:restartAt=1;}saveSettings();assert(server.code==409&&writes==0&&releases==0);}
 defaults();storageWrite=false;saveSettings();assert(server.code==500&&!otaBusy&&!clearFeedbackOnRestart&&starts==1);
 defaults();saveSettings();assert(server.code==200&&otaBusy&&clearFeedbackOnRestart&&restartAt==1100&&writes==1);
 assert(pixelPins.size()==2 && pixelPins[0]==21&&pixelPins[1]==8); // Old pins cleared, not remapped live.
 ipmi::PinSettings saved;assert(!ipmi::decodePinRecord(pinBlob.data(),pinBlob.size(),saved)&&saved.externalRgb==8&&saved.externalBrightness==32&&saved.externalOffBrightness==2&&saved.externalRgbOrder==1&&saved.casePled==9);
 loadPinSettings();assert(pinConfig.externalBrightness==32&&pinConfig.externalOffBrightness==2&&pinConfig.casePled==9);
 sendSettings();assert(server.body.find("\"external_rgb\":8")!=std::string::npos&&server.body.find("\"on_brightness\":32")!=std::string::npos&&server.body.find("rgb_enabled")==std::string::npos);
 defaults();ipmi::LegacyPinSettings old;old.power=9;auto p=reinterpret_cast<uint8_t*>(&old);pinBlob={p,p+sizeof(old)};loadPinSettings();assert(pinConfig.power==9);
 defaults();pinNamespace=false;freshInstall=true;loadPinSettings();
 assert(pinConfig.profile==3&&pinConfig.casePled==9&&pinConfig.casePower==11&&writes==1);
 pinConfig=ipmi::PinSettings{};loadPinSettings();assert(pinConfig.profile==3&&pinConfig.casePled==9);
 defaults();pinNamespace=false;freshInstall=false;loadPinSettings();assert(pinConfig.profile==0&&pinConfig.casePled==0&&writes==0);
 defaults();pinNamespace=false;freshInstall=true;storageWrite=false;loadPinSettings();
 assert(pinConfig.profile==0&&pinConfig.casePled==0);
 defaults();server.fields.back().second="0";saveSettings();assert(server.code==200);
 loadPinSettings();assert(pinConfig.casePower==0);
 defaults();server.fields.back().second="9";saveSettings();assert(server.code==400);
 defaults();server.fields.back().second="10";saveSettings();assert(server.code==400);
 defaults();server.fields.back().second="1";ipmi::setThermalOptions(thermalConfig,true,false);
 thermalConfig.sensorTypeA=ipmi::THERMISTOR_B3950;saveSettings();assert(server.code==400);
 puts("PASS: 13-field GPIO settings, fresh PCB preset persistence, older default preservation, case switch conflicts/disabled and storage failure");
}

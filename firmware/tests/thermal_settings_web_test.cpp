#include <cassert>
#include <cstring>
#include <cstdio>
#include <map>
#include <string>
#include <vector>
#include "../MiniIPMIMatter/ThermalProtection.h"
struct String:std::string {using std::string::string;using std::string::operator=;String(unsigned u):std::string(std::to_string(u)){} String(std::string s):std::string(s){} };
ipmi::PinSettings pinConfig;
ipmi::ThermalSettings thermalConfig;
ipmi::ThermalMonitor thermalMonitor;
bool thermalInputsOk=true;
bool loggedIn=true,headersOk=true,relayActive=false,otaBusy=false,matterCommandPending=false,thermalLatched=false;
bool thermalLatchStorageFailed=false,manualPcLocked=false,psuTripStorageFailed=false;
constexpr bool ENABLE_POWER_CONTROL=true,ENABLE_PLED=true;
uint32_t restartAt=0;
uint32_t millis(){return 800;}
unsigned lockoutRemaining(uint32_t){return 0;}
bool authorised(){return loggedIn;}bool mutationHeaderOk(){return headersOk;}
void logEvent(const char *){}
bool thermalSafeToClear(uint32_t){return true;}
bool psuTripOutput=false;
void setPsuTrip(bool active){psuTripOutput=active;} // Real firmware supplies GPIO10.
void applyPsuTrip(){setPsuTrip(manualPcLocked || thermalLatched || psuTripStorageFailed);}
enum class ThermalCutoffPhase {Idle};ThermalCutoffPhase thermalCutoffPhase=ThermalCutoffPhase::Idle;
struct Server {
 std::vector<std::pair<String,String>> fields;
 String body;int code=0;
 int args(){return int(fields.size());}
 String argName(int i){return fields.at(i).first;}
 String arg(const char *n){for(auto &x:fields)if(x.first==n)return x.second;return "";}
 String header(const char*){return "YES";}
 void send(int c,const char*,String b){code=c;body=b;}
} server;
void apiError(int code,const char*msg){server.code=code;server.body=msg;}
std::vector<uint8_t> saved;
struct Preferences {bool begin(const char*,bool){return true;}size_t putBytes(const char*,const void *p,size_t n){const uint8_t *b=(const uint8_t*)p;saved.assign(b,b+n);return n;}size_t putBool(const char*,bool){return 1;}void end(){} };
#include "../MiniIPMIMatter/ThermalWeb.h"
void init(){server=Server{};thermalConfig=ipmi::ThermalSettings{};thermalMonitor=ipmi::ThermalMonitor{};
     restartAt=0;loggedIn=headersOk=true;thermalLatched=relayActive=otaBusy=matterCommandPending=false;saved.clear();
     server.fields={{"gpio_a","1"},{"gpio_b","2"},{"sensor_type_a","1"},{"sensor_type_b","2"},
           {"warning_c","55"},{"critical_c","70"},{"rise_tenths","20"},{"auto_shutdown","0"},{"protection_enabled","1"}};}
int main(){
  init();sendThermalSettings();assert(server.code==200);assert(server.body.find("\"sensor_type_a\":2")!=std::string::npos);
  init();saveThermalSettings();assert(server.code==200&&saved.size()==12&&restartAt==1800);
  ipmi::ThermalSettings t;memcpy(&t,saved.data(),sizeof(t));assert(t.sensorTypeA==1&&t.sensorTypeB==2&&ipmi::thermalProtectionEnabled(t));
  init();server.fields[2].second="3";saveThermalSettings();assert(server.code==400&&saved.empty());
  init();server.fields[3].second="-1";saveThermalSettings();assert(server.code==400&&saved.empty());
  init();server.fields.pop_back();saveThermalSettings();assert(server.code==400&&saved.empty());
  init();server.fields[2].first="gpio_a";saveThermalSettings();assert(server.code==400&&saved.empty());
  init();loggedIn=false;saveThermalSettings();assert(saved.empty());
  init();server.fields[7].second="1";saveThermalSettings();assert(server.code==423&&saved.empty());
  init();server.fields[8].second="0";saveThermalSettings();assert(server.code==200);
  ipmi::ThermalSettings off;memcpy(&off,saved.data(),sizeof(off));assert(!ipmi::thermalProtectionEnabled(off));
  init();server.fields[8].second="2";saveThermalSettings();assert(server.code==400&&saved.empty());
  init();server.fields[2].second="2";server.fields[7].second="1";saveThermalSettings();assert(server.code==400);
  init();server.fields[7].second="1";thermalMonitor.probes[0].state=ipmi::ProbeState::Active;saveThermalSettings();assert(server.code==200);
  init();thermalLatched=true;saveThermalSettings();assert(server.code==409&&saved.empty());
  init();thermalLatched=true;psuTripOutput=true;clearThermalAlarm();
  assert(server.code==200 && !thermalLatched && !psuTripOutput);
  init();thermalLatched=true;manualPcLocked=true;psuTripOutput=true;clearThermalAlarm();
  assert(server.code==200 && !thermalLatched && manualPcLocked && psuTripOutput);
  puts("PASS: thermal API persists disabled/required sensor inputs and master switch with strict validation and safety guards");
}

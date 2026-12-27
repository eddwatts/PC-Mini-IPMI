#include <cassert>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>
struct String:std::string {
    using std::string::string; using std::string::operator=;
    String(std::string s):std::string(s){}
};
namespace ipmi {enum class PowerState {Off,On,Unknown};}
bool loggedIn=true,headersOk=true,manualPcLocked=false,psuTripStorageFailed=false;
bool thermalLatched=false,relayActive=false,otaBusy=false,setupActive=false,matterCommandPending=false;
uint32_t restartAt=0;
constexpr bool ENABLE_PLED=true;
constexpr unsigned TELEMETRY_TIMEOUT_MS=10000;
uint32_t millis(){return 10000;}
unsigned lockoutRemaining(uint32_t){return 0;}
void pollPled(uint32_t){}
ipmi::PowerState currentPower=ipmi::PowerState::Off;
ipmi::PowerState hardwareState(uint32_t){return currentPower;}
struct Telemetry {bool isFresh=false;bool fresh(uint32_t,uint32_t){return isFresh;}}telemetry;
enum class ThermalCutoffPhase {Idle,ResetPulse,HoldingPower};
ThermalCutoffPhase thermalCutoffPhase=ThermalCutoffPhase::Idle;
std::vector<std::string> events;
void logEvent(const char *message){events.emplace_back(message);}
bool authorised(){return loggedIn;}
bool mutationHeaderOk(){return headersOk;}
void apiError(int,const char*);
bool psuTripOutput=false;
bool psuTripRequested(){return thermalLatched || manualPcLocked || psuTripStorageFailed;}
void applyPsuTrip(){psuTripOutput=psuTripRequested();}
struct Server {
  int code=0;std::string body;unsigned formFields=0;bool confirmed=true;
  unsigned args(){return formFields;}
  String header(const char*){return confirmed?"YES":"NO";}
  void send(int c,const char*,String b){code=c;body=b;}
}server;
void apiError(int c,const char *msg){server.code=c;server.body=msg;}
std::map<std::string,bool> stored;
bool beginWorks=true,writeWorks=true;
struct Preferences {
  bool begin(const char*,bool){return beginWorks;}
  unsigned putBool(const char *key,bool v){if(!writeWorks)return 0;stored[key]=v;return 1;}
  void end(){}
};
#include "../MiniIPMIMatter/PcLockWeb.h"
void reset(){server=Server{};stored.clear();events.clear();beginWorks=writeWorks=true;
 loggedIn=headersOk=true;manualPcLocked=psuTripStorageFailed=thermalLatched=false;
 relayActive=otaBusy=setupActive=matterCommandPending=false;currentPower=ipmi::PowerState::Off;
 thermalCutoffPhase=ThermalCutoffPhase::Idle;telemetry.isFresh=false;psuTripOutput=false;}
int main(){
  reset();setManualPcLock(true);assert(server.code==200 && manualPcLocked && psuTripOutput && stored.at("manualLock"));
  setManualPcLock(false);assert(server.code==200 && !manualPcLocked && !psuTripOutput && !stored.at("manualLock"));
  reset();thermalLatched=true;applyPsuTrip();setManualPcLock(true);setManualPcLock(false);
  assert(server.code==200 && !manualPcLocked && thermalLatched && psuTripOutput && stored.at("manualLock")==false);
  reset();currentPower=ipmi::PowerState::On;setManualPcLock(true);
  assert(server.code==409 && !manualPcLocked && !psuTripOutput && stored.empty());
  reset();currentPower=ipmi::PowerState::Unknown;setManualPcLock(true);
  assert(server.code==409 && stored.empty());
  reset();telemetry.isFresh=true;setManualPcLock(true);
  assert(server.code==409 && stored.empty());
  reset();headersOk=false;setManualPcLock(true);assert(server.code==403 && stored.empty());
  reset();loggedIn=false;setManualPcLock(true);assert(stored.empty() && !psuTripOutput);
  reset();server.confirmed=false;setManualPcLock(true);assert(server.code==403 && stored.empty());
  reset();server.formFields=1;setManualPcLock(true);assert(server.code==400 && stored.empty());
  reset();relayActive=true;setManualPcLock(true);assert(server.code==409 && stored.empty());
  reset();thermalCutoffPhase=ThermalCutoffPhase::HoldingPower;setManualPcLock(true);
  assert(server.code==409 && stored.empty());
  reset();writeWorks=false;setManualPcLock(true);assert(server.code==500 && !manualPcLocked && !psuTripOutput && stored.empty());
  reset();psuTripStorageFailed=true;psuTripOutput=true;setManualPcLock(false);
  assert(server.code==200 && !psuTripStorageFailed && !psuTripOutput && stored.count("manualLock")!=0);
  reset();setManualPcLock(true);writeWorks=false;setManualPcLock(false);
  assert(server.code==500 && manualPcLocked && psuTripOutput && stored.at("manualLock"));
  puts("PASS: manual PC lock enforces off-state, authentication, NVS persistence and independent thermal latch");
}

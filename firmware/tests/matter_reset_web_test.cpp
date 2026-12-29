#include <cassert>
#include <cstdint>
#include <string>
#include <vector>
#include <cstdio>
#define portENTER_CRITICAL(x) ((void)(x))
#define portEXIT_CRITICAL(x) ((void)(x))
constexpr int CHIP_NO_ERROR=0;
bool loggedIn=true,headerOk=true,matterStarted=true,setupActive=false,wifiConfigOk=true,configOk=true;
bool otaBusy=false,matterCommandPending=false,relayActive=false;
int commandMux=0;
uint32_t restartAt=0,clockNow=100,cooldown=0;
unsigned releases=0,stops=0,starts=0,feedbacks=0,publishes=0,decommissions=0;
std::vector<std::string> logs;
uint32_t millis(){return clockNow;}
uint32_t lockoutRemaining(uint32_t){return cooldown;}
bool authorised(){return loggedIn;}
bool mutationHeaderOk(){return headerOk;}
void logEvent(const char *s){logs.emplace_back(s);}
void relaysOff(){++releases;}
void stopHdd(){++stops;}
void startHdd(){++starts;}
void pollFeedback(uint32_t){++feedbacks;}
void pollMatterPublish(bool force){assert(force);++publishes;}
struct Server {int code=0;std::string confirm="YES",body;
 std::string header(const char *){return confirm;}
 void send(int c,const char *,const char *b){code=c;body=b;}
} server;
void apiError(int c,const char *s){server.code=c;server.body=s;}
bool onChipTask=false,disableSaveOk=true;
unsigned preferenceWrites=0;
bool disableMatterPreference(){++preferenceWrites;return disableSaveOk;}
struct MatterStub {void decommission(){assert(onChipTask);++decommissions;}} Matter;
namespace chip {namespace DeviceLayer {
struct Manager {int result=0;unsigned schedules=0;void (*callback)(intptr_t)=nullptr;
 int ScheduleWork(void (*f)(intptr_t),intptr_t){++schedules;if(result==0)callback=f;return result;}
} manager;
Manager &PlatformMgr(){return manager;}
}}
#include "../MiniIPMIMatter/MatterResetWeb.h"
void defaults(){
 loggedIn=headerOk=matterStarted=wifiConfigOk=configOk=true;
 setupActive=otaBusy=matterCommandPending=relayActive=false;restartAt=cooldown=0;
 clockNow=100;releases=stops=starts=feedbacks=publishes=decommissions=0;
 logs.clear();server=Server{};chip::DeviceLayer::manager=chip::DeviceLayer::Manager{};
 matterResetPending=false;matterResetDue=0;disableSaveOk=true;preferenceWrites=0;
}
int main(){
 defaults();loggedIn=false;requestMatterReset();assert(logs.empty()&&!matterResetPending&&!otaBusy);
 defaults();headerOk=false;requestMatterReset();assert(server.code==403&&!otaBusy&&releases==0);
 defaults();server.confirm="NO";requestMatterReset();assert(server.code==403&&!otaBusy);
 defaults();matterStarted=false;requestMatterReset();assert(server.code==409&&!otaBusy);
 defaults();setupActive=true;requestMatterReset();assert(server.code==409&&!otaBusy);
 defaults();wifiConfigOk=false;requestMatterReset();assert(server.code==409&&!otaBusy);
 defaults();configOk=false;requestMatterReset();assert(server.code==409&&!otaBusy);
 for(unsigned flag=0;flag<5;++flag){defaults();switch(flag){case 0:otaBusy=true;break;case 1:matterCommandPending=true;break;case 2:relayActive=true;break;case 3:cooldown=1;break;default:restartAt=1;}
 requestMatterReset();assert(server.code==409&&!matterResetPending&&releases==0&&decommissions==0);}
 defaults();disableSaveOk=false;requestMatterReset();assert(server.code==500&&!otaBusy&&!matterResetPending&&!releases);
 defaults();requestMatterReset();assert(preferenceWrites==1&&server.code==202&&matterResetPending&&otaBusy&&releases==1&&stops==1&&publishes==1&&decommissions==0);
 requestMatterReset();assert(server.code==409&&releases==1); // Repeated request cannot schedule twice.
 pollMatterReset(1099);assert(chip::DeviceLayer::manager.schedules==0);
 pollMatterReset(1100);assert(!matterResetPending&&chip::DeviceLayer::manager.schedules==1&&decommissions==0);
 pollMatterReset(1200);assert(chip::DeviceLayer::manager.schedules==1);
 onChipTask=true;chip::DeviceLayer::manager.callback(0);onChipTask=false;assert(decommissions==1&&otaBusy);
 defaults();clockNow=UINT32_MAX-500;requestMatterReset();pollMatterReset(UINT32_MAX-1);assert(chip::DeviceLayer::manager.schedules==0);pollMatterReset(499);assert(chip::DeviceLayer::manager.schedules==1);
 defaults();chip::DeviceLayer::manager.result=1;requestMatterReset();pollMatterReset(1100);assert(!otaBusy&&!matterResetPending&&starts==1&&decommissions==0&&logs.back().find("failed to schedule")!=std::string::npos);
 puts("PASS: actual reset handler authentication, confirmation, credential/maintenance guards, delayed CHIP execution, duplicate prevention, rollover and scheduling failure");
}

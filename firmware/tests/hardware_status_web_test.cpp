#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include "HardwareStatus.h"
#include "ThermalProtection.h"
#include "CasePowerButton.h"
#include "DutyCycle.h"
using namespace ipmi;
enum {GPIO_IN_REG,GPIO_IN1_REG,GPIO_OUT_REG,GPIO_OUT1_REG};
static uint32_t regs[4];
#define REG_READ(x) (regs[x])
PinSettings pinConfig=preset(BoardProfile::RevMN);
ThermalSettings thermalConfig;
ThermalMonitor thermalMonitor;
CasePowerButton casePowerButton;
constexpr unsigned PSU_TRIP_GPIO=10;
constexpr bool ENABLE_PLED=true,PLED_ACTIVE_LOW=true,ENABLE_HDD_LED=true,HDD_LED_ACTIVE_LOW=true,ENABLE_POWER_CONTROL=false;
bool casePowerInputReady=true,pledStable=true,hddRunning=true,setupActive=false,thermalInputsOk=true,trip=false,authed=true;
uint32_t previousFeedback=0x00ff00;
uint8_t previousLedBrightness=16;
bool psuTripRequested(){return trip;}
bool authorised(){return authed;}
DutySample hddSnapshot(){return {25.5f,9,1000000,true};}
struct {int code=0;std::string body;void send(int c,const char *,const char *b){code=c;body=b;}} server;
void apiError(int c,const char *b){server.send(c,"text/plain",b);}
#include "HardwareStatusWeb.h"
int main(){
    assert(sampledSignal(38,true,0,1u<<6).level==1);
    assert(sampledSignal(48,true,0,1u<<16).level==1);
    assert(sampledSignal(0,false,~0u,~0u).level==-1);
    assert(!strcmp(activeJson({6,0},true),"true")&&!strcmp(activeJson({6,1},true),"false"));
    regs[GPIO_IN_REG]=1u<<7; // PLED and button LOW; HDD HIGH
    regs[GPIO_OUT_REG]=(1u<<4)|(1u<<9)|(1u<<10);
    casePowerButton.poll(false,false,true,false,false,1);
    casePowerButton.poll(true,false,true,false,false,2);
    casePowerButton.poll(true,false,true,false,false,40);
    trip=true;
    setThermalOptions(thermalConfig,true,false);
    thermalConfig.sensorTypeA=THERMISTOR_B3950;
    auto &probe=thermalMonitor.probes[0];probe.state=ProbeState::Active;probe.tempC=37.2f;probe.lastMillivolts=1200;probe.validStreak=3;
    sendHardwareStatus();assert(server.code==200);
    assert(server.body.find("\"power\":[4,1]")!=std::string::npos);
    assert(server.body.find("\"reset\":[5,0]")!=std::string::npos);
    assert(server.body.find("\"case_led\":[9,1]")!=std::string::npos);
    assert(server.body.find("\"trip\":[10,1]")!=std::string::npos);
    assert(server.body.find("\"case_button\":[11,0,true,true,true]")!=std::string::npos);
    assert(server.body.find("\"pled\":[6,0,true,true]")!=std::string::npos);
    assert(server.body.find("\"hdd\":[7,1,false,25.5,9]")!=std::string::npos);
    assert(server.body.find("\"rgb\":[21,true,0,16,0,16]")!=std::string::npos);
    assert(server.body.find("[1,\"active\",37.2,1200]")!=std::string::npos);
    assert(server.body.find("[2,\"disabled\",null,null]")!=std::string::npos);
    assert(regs[GPIO_OUT_REG]==((1u<<4)|(1u<<9)|(1u<<10))); // read only
    pinConfig.casePower=0;casePowerInputReady=false;pinConfig.casePled=0;previousFeedback=0xffffffff;
    sendHardwareStatus();assert(server.body.find("\"case_button\":[0,null,null,null,null]")!=std::string::npos);
    assert(server.body.find("\"case_led\":[0,null]")!=std::string::npos);
    assert(server.body.find("\"rgb\":[21,false")!=std::string::npos);
    authed=false;server.code=0;server.body.clear();sendHardwareStatus();assert(!server.code&&server.body.empty());
    puts("PASS: authenticated read-only sampled inputs, output latch, upper GPIO bank, held/forwarded case switch, RGB command, cached ADC and disabled/unknown values");
}

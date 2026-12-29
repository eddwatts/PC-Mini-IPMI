#include <cassert>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#define portMUX_TYPE int
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(m) ((void)(m))
#define portEXIT_CRITICAL(m) ((void)(m))
constexpr bool ENABLE_MATTER_SERIAL_TRACE=true;
uint32_t clockNow=123,matterOperationalAt=0;
uint32_t millis(){return clockNow;}
bool pending=true,pairBoot=true;
std::atomic<bool> matterOperational{false};
bool matterBootPending(){return pending;}
bool matterInPairingBoot(){return pairBoot;}
struct SerialStub {
    std::string output;
    bool connected=true;
    int capacity=128;
    operator bool()const{return connected;}
    int availableForWrite(){return capacity;}
    void println(const char *msg){output+=msg;output+='\n';}
    template<class... Args>void printf(const char *format,Args... args){
        char line[256];snprintf(line,sizeof(line),format,args...);output+=line;
    }
    size_t write(const uint8_t *data,size_t n){output.append(reinterpret_cast<const char*>(data),n);return n;}
} Serial;
enum matterEvent_t{MATTER_COMMISSIONING_SESSION_STARTED,MATTER_COMMISSIONING_SESSION_STOPPED,MATTER_COMMISSIONING_WINDOW_OPEN,MATTER_COMMISSIONING_WINDOW_CLOSED,MATTER_COMMISSIONING_COMPLETE,MATTER_FAIL_SAFE_TIMER_EXPIRED,MATTER_FABRIC_COMMITTED,MATTER_FABRIC_UPDATED,MATTER_FABRIC_WILL_BE_REMOVED,MATTER_FABRIC_REMOVED,MATTER_SECURE_SESSION_ESTABLISHED,MATTER_DNSSD_INITIALIZED,MATTER_DNSSD_RESTART_NEEDED,MATTER_WIFI_CONNECTIVITY_CHANGE,MATTER_INTERNET_CONNECTIVITY_CHANGE,MATTER_INTERFACE_IP_ADDRESS_CHANGED,MATTER_OPERATIONAL_NETWORK_STARTED,MATTER_OPERATIONAL_NETWORK_ENABLED,MATTER_SERVER_READY,MATTER_BLE_DEINITIALIZED,MATTER_CHIPOBLE_CONNECTION_ESTABLISHED,MATTER_CHIPOBLE_CONNECTION_CLOSED};
#include "../MiniIPMIMatter/MatterTrace.h"
int emit(const char *format,...) {
    va_list args;va_start(args,format);int result=logSink(format,args);va_end(args);return result;
}
int main() {
    startMatterTrace();assert(logSink && matterTraceActive);
    emit("RX message %d",42);
    traceMatterEvent(MATTER_COMMISSIONING_COMPLETE);
    traceMatterFabricProbe(true,true);
    Serial.connected=false;pollMatterTrace(clockNow);
    assert(Serial.output.find("RX message")==std::string::npos);
    Serial.connected=true;
    for(int i=0;i<20;++i)pollMatterTrace(clockNow);
    assert(Serial.output.find("RX message 42")!=std::string::npos);
    assert(Serial.output.find("CommissioningComplete")!=std::string::npos);
    assert(Serial.output.find("retained fabric=yes failsafe-disarmed=yes")!=std::string::npos);
    for(int i=0;i<300;++i)emit("sdk flood %d",i);
    traceMatterEvent(MATTER_FAIL_SAFE_TIMER_EXPIRED);
    for(int i=0;i<30;++i)pollMatterTrace(clockNow);
    assert(Serial.output.find("trace buffer overflow")!=std::string::npos);
    assert(Serial.output.find("fail-safe timer expired")!=std::string::npos);
    clockNow+=360000;pollMatterTrace(clockNow);assert(matterTraceActive);
    pairBoot=false;matterOperational=true;matterOperationalAt=clockNow;pollMatterTrace(clockNow);
    assert(matterTraceActive);clockNow+=59999;pollMatterTrace(clockNow);assert(matterTraceActive);
    ++clockNow;pollMatterTrace(clockNow);
    assert(!matterTraceActive && !logSink);
    puts("PASS: SDK hook, named events, disconnected USB, overflow priority, pairing trace lifetime and restoration");
}

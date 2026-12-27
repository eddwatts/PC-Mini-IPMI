#include "../MiniIPMIMatter/Telemetry.h"
#include "../MiniIPMIMatter/Credentials.h"
#include <assert.h>
#include <stdio.h>
#include <string>

static const char *sample="CPU:45,CPUT:62.5,GPU:30,GPUT:55.0,VRAM:4.2/12.0,RAM:16.5/32.0,NET:LAN,SPEED:1000 Mbps,DOWN:125.5,UP:10.2";
bool parse(const std::string &s, uint32_t now, ipmi::Telemetry &t) {
    char buffer[1024];snprintf(buffer,sizeof(buffer),"%s",s.c_str());
    return ipmi::parseTelemetry(buffer,now,t);
}
int main() {
    assert(ipmi::validWifiCredentials("MySSID","wifi-pass"));
    assert(ipmi::validWifiCredentials("MySSID","")); // Explicit open network.
    assert(!ipmi::validWifiCredentials("CHANGE_ME","wifi-pass"));
    assert(!ipmi::validWifiCredentials("MySSID","CHANGE_ME"));
    assert(!ipmi::validWebCredentials("admin","short"));
    assert(!ipmi::validWebCredentials("admin","CHANGE_ME"));
    assert(!ipmi::validWebCredentials("","long-web-password"));
    assert(ipmi::validWebCredentials("admin","long-web-password"));
    // Web password failure must never gate an otherwise valid Wi-Fi setup.
    assert(ipmi::validWifiCredentials("MySSID","wifi-pass") &&
           !ipmi::validWebCredentials("admin","short"));
    ipmi::Telemetry t;
    assert(!t.fresh(1,10000));
    assert(parse(sample,100,t));
    assert(t.cpuLoad==45 && t.cpuTemp==62.5f && t.ramTotal==32 && t.netDown==125.5f);
    assert(t.fresh(100,10000) && t.fresh(10099,10000) && !t.fresh(10100,10000));
    assert(!parse("CPU:44,CPUT:52",1000,t) && t.lastUpdate==100 && t.cpuLoad==45);
    assert(!parse(std::string(sample)+",CPU:0",2000,t));
    for(const char *bad:{"nan","inf","garbage","101","42oops","-2"}) {
        std::string s=sample;s.replace(s.find("45"),2,bad);assert(!parse(s,2000,t));
    }
    std::string invalidPair=sample;invalidPair.replace(invalidPair.find("4.2/12.0"),8,"15/12");
    assert(!parse(invalidPair,2000,t));
    assert(parse("CPU:-1,CPUT:-1,GPU:-1,GPUT:-1,VRAM:-1/-1,RAM:-1/-1,NET:N/A,SPEED:N/A,DOWN:-1,UP:-1",3000,t));
    assert(t.cpuTemp==-1 && t.vramUsed==-1 && t.fresh(3001,10000));
    assert(parse(sample,UINT32_MAX-5,t));assert(t.fresh(10,10000));
    assert(parse(std::string(sample)+",FUTURE:123",22,t));
    ipmi::LineReceiver<256> rx;unsigned complete=0;
    for(char c:std::string(sample)+"\r\n") if(char *line=rx.push(c)){assert(parse(line,30,t));++complete;}
    assert(complete==1);
    for(char c:std::string(300,'x')+sample+"\n") assert(!rx.push(c));
    complete=0;for(char c:std::string(sample)+"\n") if(rx.push(c)) ++complete;
    assert(complete==1); // recover after oversized line, never parse its tail
    assert(!rx.push('C'));rx.reset();assert(!rx.push('\n'));
    using P=ipmi::PowerState;
    for(P state:{P::Unknown,P::Transition,P::Blinking})
        for(const char *action:{"on","shutdown","forceoff","reset"}) assert(!ipmi::permits(action,state));
    assert(ipmi::permits("on",P::Off) && !ipmi::permits("on",P::On));
    for(const char *action:{"shutdown","forceoff","reset"})
        assert(ipmi::permits(action,P::On) && !ipmi::permits(action,P::Off));
    assert(!ipmi::permits("nonsense",P::On));
    puts("PASS: independent Wi-Fi/web credentials, telemetry, malformed packets, rollover, line framing and power policy");
}

#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
#define CONFIG_LWIP_IPV6 1
constexpr int WIFI_STA=1;
constexpr char DEVICE_HOSTNAME[]="pc-ipmi";
bool stationNetworkReady=false,wifiConfigOk=true,plannedMatter=false;
std::vector<std::string> calls;
struct FakeWiFi {
    bool modeSuccess=true,arduinoStation=false;
    void setHostname(const char *){calls.emplace_back("hostname");}
    bool mode(int value) {
        assert(value==WIFI_STA);calls.emplace_back("station");
        if(!modeSuccess)return false;
        arduinoStation=true;return true;
    }
    void enableIPv6(bool enabled){assert(enabled&&arduinoStation);calls.emplace_back("IPv6");}
} WiFi;
bool matterBootPending(){return plannedMatter;}
unsigned millis(){return 17;}
void logEvent(const char *){calls.emplace_back("error");}
void startWifiAttempt(unsigned now) {
    assert(now==17 && WiFi.arduinoStation && stationNetworkReady);
    calls.emplace_back("connect");
}
#include "../MiniIPMIMatter/NetworkStartup.h"
int main() {
    assert(startNormalNetwork());
    assert((calls==std::vector<std::string>{"hostname","station","connect"}));
    calls.clear();WiFi.arduinoStation=false;plannedMatter=true;
    assert(startNormalNetwork());
    assert((calls==std::vector<std::string>{"hostname","station","IPv6","connect"}));
    // No use of Matter or duplicate interface creation in this helper.
    calls.clear();WiFi.arduinoStation=false;WiFi.modeSuccess=false;
    assert(!startNormalNetwork() && !stationNetworkReady);
    assert((calls==std::vector<std::string>{"hostname","station","error"}));
    puts("PASS: independent station setup; IPv6 only when Matter startup requested; Matter deferred to normal loop");
}

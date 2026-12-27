#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
#include <stdexcept>
constexpr int WIFI_STA=1;
constexpr char DEVICE_HOSTNAME[]="pc-ipmi";
bool stationNetworkReady=false,wifiConfigOk=true;
std::vector<std::string> calls;
bool platformStationExists=false;
struct FakeWiFi {
    bool modeSuccess=true,arduinoStation=false;
    void setHostname(const char *){calls.emplace_back("hostname");}
    bool mode(int value) {
        assert(value==WIFI_STA);calls.emplace_back("station");
        if(!modeSuccess)return false;
        // WiFiGeneric creates WIFI_STA_DEF when its cached pointer is empty.
        if(platformStationExists && !arduinoStation)throw std::runtime_error("duplicate WIFI_STA_DEF");
        arduinoStation=platformStationExists=true;return true;
    }
} WiFi;
unsigned millis(){return 17;}
void logEvent(const char *){calls.emplace_back("error");}
void startWifiAttempt(unsigned now) {
    assert(now==17 && WiFi.arduinoStation && stationNetworkReady);
    calls.emplace_back("connect");
}
void setupMatter() {
    // Matter reuses the named interface if present; otherwise it creates one.
    platformStationExists=true;calls.emplace_back("matter");
}
#include "../MiniIPMIMatter/NetworkStartup.h"
int main() {
    // The old Matter-first path reproduces the reported interface collision.
    bool reproduced=false;try{setupMatter();WiFi.mode(WIFI_STA);}catch(const std::runtime_error &){reproduced=true;}
    assert(reproduced);calls.clear();platformStationExists=false;WiFi.arduinoStation=false;
    assert(startNormalNetwork());
    assert((calls==std::vector<std::string>{"hostname","station","connect","matter"}));
    // BLE-only commissioning still needs the Arduino station interface, even
    // without application-supplied Wi-Fi credentials.
    calls.clear();platformStationExists=false;WiFi.arduinoStation=false;wifiConfigOk=false;
    assert(startNormalNetwork());
    assert((calls==std::vector<std::string>{"hostname","station","matter"}));
    calls.clear();platformStationExists=false;WiFi.arduinoStation=false;WiFi.modeSuccess=false;
    assert(!startNormalNetwork() && !stationNetworkReady);
    assert((calls==std::vector<std::string>{"hostname","station","error"}));
    puts("PASS: real startup helper prevents Matter-first interface collision, supports BLE-only setup and defers Matter on Wi-Fi init failure");
}

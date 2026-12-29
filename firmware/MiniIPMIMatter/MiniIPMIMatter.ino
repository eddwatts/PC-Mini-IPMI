/* PC Mini IPMI v0.4.8-matter-preview.7 — ESP32-S3, Arduino-ESP32 3.3.12.
 * Native USB CDC accepts Scarab telemetry and the Mini IPMI discovery probe.
 * Optional, default-DISABLED experimental thermal shutdown. Test before wiring PC.
 */
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include "CableTelemetry.h"
#include <nvs.h>
#include <nvs_flash.h> // NVS? USB diagnostics and persistent history storage
#include <time.h>
#include <Matter.h>
#include <esp32-hal-bt.h>
#include <app/server/Server.h>
#include <esp_timer.h>
#include <esp_random.h>
#include <esp_ota_ops.h>
#include <soc/gpio_reg.h>
#include <soc/soc.h>
#include <freertos/queue.h>
#include <memory>
#include <atomic>
#include "Config.h"
#include "Credentials.h"
#include "DeviceSettings.h"
#include "NetworkSettings.h"
#include "Telemetry.h"
#include "DutyCycle.h"
#include "PowerPolicy.h"
#include "CasePowerButton.h"
#include "Dashboard.h"
#include "GzipSocketWeb.h"
#include "MemoryDiagnostics.h"
#include "JsonChunks.h"
#include "PinSettings.h"
#include "FeedbackPolicy.h"
#include "IdentifyPolicy.h"
#include "StatusColours.h"
#include "PowerHistory.h"
#include "PasswordRecovery.h"
#include "ThermalProtection.h"

#if !defined(CONFIG_IDF_TARGET_ESP32S3)
#error "Select ESP32S3 Dev Module; this build targets the S3, not the C6 or Pico."
#endif
#if !ARDUINO_USB_CDC_ON_BOOT
#error "Enable USB CDC On Boot for the Windows sensor service."
#endif
#if !CONFIG_ESP_MATTER_ENABLE_DATA_MODEL
#error "Install Arduino-ESP32 3.3.12 with Matter support."
#endif
static_assert(HDD_WINDOW_MS>=100 && HDD_WINDOW_MS<=10000, "HDD window out of range");
static_assert(FORCE_OFF_MS>=5000 && FORCE_OFF_MS<=8000, "Force off must be 5-8 seconds");
static_assert(ACTION_LOCKOUT_MS>FORCE_OFF_MS, "Lockout must cover the full pulse");

ipmi::PinSettings pinConfig; // Immutable for this boot; changes require restart.
ipmi::StatusColours colourConfig; // Saved independently; can be updated live.
ipmi::ThermalSettings thermalConfig; // 2 optional ADC1 thermistors, NVS separate.
ipmi::ThermalMonitor thermalMonitor;
uint32_t outputLowMask=0,outputHighMask=0;
String wifiSsid=WIFI_SSID,wifiPassword=WIFI_PASSWORD,webUsername=WEB_USERNAME,webPassword=WEB_PASSWORD;
String setupSsid,setupPassword;
String deviceName=MATTER_DEVICE_NAME;
bool setupActive=false,setupRequestedAtBoot=false,stationNetworkReady=false;
void printSetupDiagnostic();
void pollFeedback(uint32_t now);
void requestSetupMode();
void setupWeb();
void requestMatterOffSerial();
WebServer server(80);
ipmi::Telemetry telemetry;
ipmi::LineReceiver<768> serialLines;
char cpuName[128]="", gpuName[128]="", identityHash[9]="00000000";
char lastIp[24]="";
uint32_t rejectedPackets=0, serialLastByte=0;
ipmi::PasswordResetChallenge passwordResetChallenge;
bool configOk=false, wifiConfigOk=false, wifiStarted=false;
int wifiBeginResult=0;
unsigned wifiAttempts=0;
int wifiLastError=0;
uint32_t wifiAttempt=0;
uint64_t controllerUptimeMs=0;
uint32_t previousTick=0;

#include "EventLog.h"
ipmi::EventLog eventLog;
portMUX_TYPE eventMux=portMUX_INITIALIZER_UNLOCKED;
void logEvent(const char *message) {
    const uint32_t seconds=uint32_t(esp_timer_get_time()/1000000);
    portENTER_CRITICAL(&eventMux);eventLog.append(seconds,message);portEXIT_CRITICAL(&eventMux);
}
void logControlRequest(const char *source,const char *action,const char *outcome) {
    char text[100];snprintf(text,sizeof(text),"%s %s: %s",source,action,outcome);logEvent(text);
}

// A hardware timer releases both outputs, independent of HTTP/Matter tasks.
portMUX_TYPE outputMux=portMUX_INITIALIZER_UNLOCKED;
std::atomic<bool> relayActive{false};
ipmi::CasePowerButton casePowerButton(CASE_POWER_DEBOUNCE_MS);
bool casePowerInputReady=false;
// The stored pin map is validated before any pin is configured.
inline bool casePowerPinAvailable(const ipmi::PinSettings &s) {
    return s.casePower && s.casePower!=10 && ipmi::externalPin(s.casePower,s.profile) &&
           !ipmi::outputOrSenseUses(s,s.casePower);
}

enum class ActionKind {None,Power,Reset,ForceOff};
ActionKind activeActionKind=ActionKind::None;
hw_timer_t *releaseTimer=nullptr;
uint32_t lastAction=0;
bool haveAction=false;
void ARDUINO_ISR_ATTR releaseOutputs() {
    REG_WRITE(GPIO_OUT_W1TC_REG,outputLowMask);
    REG_WRITE(GPIO_OUT1_W1TC_REG,outputHighMask);
    relayActive=false;
}
void relaysOff() {
    if(releaseTimer)timerStop(releaseTimer);
    portENTER_CRITICAL(&outputMux);
    REG_WRITE(GPIO_OUT_W1TC_REG,outputLowMask);
    REG_WRITE(GPIO_OUT1_W1TC_REG,outputHighMask);
    relayActive=false;
    casePowerButton.cancel(); // A held button must not re-arm through maintenance.
    portEXIT_CRITICAL(&outputMux);
}
bool pulseRelay(unsigned pin,uint32_t duration) {
    if(!releaseTimer)return false;
    portENTER_CRITICAL(&outputMux);
    timerStop(releaseTimer);timerWrite(releaseTimer,0);
    timerAlarm(releaseTimer,uint64_t(duration)*1000,false,0);
    relayActive=true;digitalWrite(pin,HIGH);timerStart(releaseTimer);
    portEXIT_CRITICAL(&outputMux);return true;
}
// A hardware hold is intentionally independent of the timed web/Matter pulse.
// poll() is edge-triggered: unlocking while a button remains pressed does not
// unexpectedly power up the PC; release and press again to forward it.
// Called only from the Arduino loop (never from a timer/Matter ISR).
void pollCasePowerButton(uint32_t now);
struct MatterCommand {unsigned id;bool on;uint32_t receivedAt;};
QueueHandle_t matterCommands=nullptr;
portMUX_TYPE commandMux=portMUX_INITIALIZER_UNLOCKED;
std::atomic<bool> matterCommandPending{false},otaBusy{false};
ipmi::PowerState gatePower=ipmi::PowerState::Unknown;
bool gateBusy=true;
uint32_t gateUpdatedAt=0;
bool matterStarted=false;
uint32_t restartAt=0;
bool clearFeedbackOnRestart=false;
extern bool thermalLatched; // declared by ThermalRuntime.h below
extern bool thermalLatchStorageFailed;
uint32_t lockoutRemaining(uint32_t now) {
    uint32_t elapsed=now-lastAction;
    return haveAction && elapsed<ACTION_LOCKOUT_MS ? ACTION_LOCKOUT_MS-elapsed:0;
}

bool pledRaw=false, pledStable=false;
uint32_t pledRawSince=0, pledStableSince=0, pledLastPoll=0, pledEdges[4]{};
unsigned pledEdgeCount=0,pledEdgeHead=0;
void pollPled(uint32_t now) {
    if(!ENABLE_PLED) return;
    bool lit=(digitalRead(pinConfig.pled)==(PLED_ACTIVE_LOW?LOW:HIGH));
    // A long HTTP request can leave a gap in samples. Do not regard that gap
    // as evidence of a stable LED; require a new settling period.
    if(uint32_t(now-pledLastPoll)>250) {
        pledRaw=pledStable=lit;pledRawSince=pledStableSince=now;
        pledEdgeCount=pledEdgeHead=0;
    }
    pledLastPoll=now;
    if(lit!=pledRaw) {pledRaw=lit;pledRawSince=now;}
    if(pledStable!=pledRaw && uint32_t(now-pledRawSince)>=PLED_DEBOUNCE_MS) {
        pledStable=pledRaw;pledStableSince=now;
        pledEdges[pledEdgeHead]=now;pledEdgeHead=(pledEdgeHead+1)%4;
        if(pledEdgeCount<4) ++pledEdgeCount;
    }
}
ipmi::PowerState hardwareState(uint32_t now) {
    if(!ENABLE_PLED) return ipmi::PowerState::Unknown;
    unsigned recent=0;
    for(unsigned i=0;i<pledEdgeCount;++i) if(uint32_t(now-pledEdges[i])<6000) ++recent;
    if(recent>=3) return ipmi::PowerState::Blinking;
    if(pledRaw!=pledStable || uint32_t(now-pledStableSince)<PLED_STABLE_MS)
        return ipmi::PowerState::Transition;
    return pledStable?ipmi::PowerState::On:ipmi::PowerState::Off;
}

ipmi::DutyCycle hddDuty;
ipmi::DutySample hddLatest;
portMUX_TYPE hddMux=portMUX_INITIALIZER_UNLOCKED;
esp_timer_handle_t hddTimer=nullptr;
bool hddRunning=false;
uint64_t hddSampleAt=0;
void ARDUINO_ISR_ATTR hddEdge() {
    portENTER_CRITICAL_ISR(&hddMux);
    bool high=pinConfig.hdd<32 ? (REG_READ(GPIO_IN_REG)&ipmi::pinMaskLow(pinConfig.hdd))!=0
        : (REG_READ(GPIO_IN1_REG)&ipmi::pinMaskHigh(pinConfig.hdd))!=0;
    hddDuty.edge(high==!HDD_LED_ACTIVE_LOW,esp_timer_get_time());
    portEXIT_CRITICAL_ISR(&hddMux);
}
void hddWindow(void *) {
    portENTER_CRITICAL(&hddMux);
    uint64_t now=esp_timer_get_time();
    hddLatest=hddDuty.sample(now);hddSampleAt=now;
    portEXIT_CRITICAL(&hddMux);
}
void stopHdd() {
    if(!hddRunning)return;
    detachInterrupt(pinConfig.hdd);esp_timer_stop(hddTimer);
    portENTER_CRITICAL(&hddMux);
    hddRunning=false;hddLatest={};hddSampleAt=0;
    portEXIT_CRITICAL(&hddMux);
}
void startHdd() {
    if(!ENABLE_HDD_LED || hddRunning)return;
    pinMode(pinConfig.hdd,INPUT_PULLUP);
    if(!hddTimer) {
        esp_timer_create_args_t args={};args.callback=hddWindow;args.name="hdd-window";
        if(esp_timer_create(&args,&hddTimer)!=ESP_OK){logEvent("HDD sampling timer unavailable");return;}
    }
    portENTER_CRITICAL(&hddMux);
    hddLatest={};hddSampleAt=0;
    hddDuty.begin(digitalRead(pinConfig.hdd)==!HDD_LED_ACTIVE_LOW,esp_timer_get_time());
    portEXIT_CRITICAL(&hddMux);
    if(esp_timer_start_periodic(hddTimer,uint64_t(HDD_WINDOW_MS)*1000)!=ESP_OK){logEvent("HDD sampling timer failed");return;}
    hddRunning=true;attachInterrupt(pinConfig.hdd,hddEdge,CHANGE);
}
ipmi::DutySample hddSnapshot() {
    portENTER_CRITICAL(&hddMux);
    auto result=hddLatest;
    if(!hddRunning || uint64_t(esp_timer_get_time())-hddSampleAt>uint64_t(HDD_WINDOW_MS)*3000)result.valid=false;
    portEXIT_CRITICAL(&hddMux);return result;
}
#include "MatterLifecycleState.h"

void printWifiDiagnostic() {
    Serial.printf("\nMINI_IPMI_WIFI_BEGIN|V:%s\n",FIRMWARE_VERSION);
    Serial.printf("Wi-Fi status: %d; attempts: %u\n",WiFi.status(),wifiAttempts);
    Serial.printf("MAC: %s\nIP: %s\nGateway: %s\n",WiFi.macAddress().c_str(),WiFi.localIP().toString().c_str(),WiFi.gatewayIP().toString().c_str());
    Serial.printf("Web login configured: %s\n",configOk?"yes":"no");
    Serial.printf("Flash: %u bytes; PSRAM: %u bytes; USB update: available; flash layout: ipmi-single-v1\n",static_cast<unsigned>(ESP.getFlashChipSize()),static_cast<unsigned>(ESP.getPsramSize()));
    Serial.printf("Matter started: %s; paired: %s; pairing boot: %s; web: %s\n",matterStarted?"yes":"no",matterOperational.load()?"yes":"no",matterInPairingBoot()?"yes":"no",webStarted?"yes":"no");
    Serial.printf("Matter fabric confirmed: %s; discovery grace: %s; remaining: %lu s\n",
        matterFabricConfirmed.load()?"yes":"no",matterSettling?"yes":"no",
        static_cast<unsigned long>((matterSettleRemainingMs(millis())+999U)/1000U));
    Serial.printf("Arduino station ready: %s\n",stationNetworkReady?"yes":"no");
    Serial.printf("Setup Wi-Fi: %s; send SETUP? for details\n",setupActive?"active":"inactive");
    printWebHeapDiagnostic("WIFI?");
    printMemoryDiagnostic();
    Serial.println("MINI_IPMI_WIFI_END");
}
void printMatterDiagnostic() {
    Serial.printf("MATTER_BEGIN|Started:%s|Paired:%s|Pairing:%s\n",matterStarted?"yes":"no",matterOperational.load()?"yes":"no",matterInPairingBoot()?"yes":"no");
    if(matterSettling) {
        Serial.printf("Fabric confirmed; HTTP off during discovery grace; restore web in %lu s (when network/heap ready, no reboot).\n",
            static_cast<unsigned long>((matterSettleRemainingMs(millis())+999U)/1000U));
    } else if(matterInPairingBoot() && !matterFabricConfirmed.load()) {
        char code[12];if(ipmi::matterManualCode(matterBootCredentials,code))Serial.printf("Pairing code: %s\n",code);
        Serial.printf("Transport: %s; remaining: %lu seconds; MATTER OFF cancels.\n",
           matterBootIntent==ipmi::MatterIntent::PairBle?"Bluetooth-assisted":"Wi-Fi only",
           static_cast<unsigned long>(ipmi::matterExpired(millis(),matterBootAt)?0:(ipmi::MATTER_PAIR_WINDOW_MS-uint32_t(millis()-matterBootAt))/1000));
    } else if(!matterOperational.load())Serial.println("Matter disabled; open the dashboard pairing panel to prepare a new code.");
    else Serial.println("Matter is paired; MATTER OFF disables it without deleting the fabric.");
    Serial.println("MATTER_END");
}
void startWifiAttempt(uint32_t now) {
    wifiAttempt=now;++wifiAttempts;wifiStarted=true;
    WiFi.begin(wifiSsid.c_str(),wifiPassword.length()?wifiPassword.c_str():nullptr);
    logEvent("Wi-Fi connection attempt started");
}
#include "ThermalRuntime.h"

void pollCasePowerButton(uint32_t now) {
    if(!casePowerInputReady)return;
    const bool pressed=digitalRead(pinConfig.casePower)==LOW;
    // PC Lock is a START inhibit, not a SHUTDOWN inhibit. Use the optically
    // isolated motherboard PLED, never Windows telemetry, to confirm PC ON.
    // Off/unknown/transitional => do not allow a *new* press while locked.
    // A shutdown hold admitted while ON remains active until physical release.
    const bool locked=psuTripRequested(); // existing NVS manual/thermal/fault lock
    const bool pcConfirmedOn=ENABLE_PLED && hardwareState(now)==ipmi::PowerState::On;
    const bool safetyBlocked=otaBusy.load() || restartAt ||
        thermalCutoffPhase!=ThermalCutoffPhase::Idle;
    const bool busy=relayActive.load() || matterCommandPending.load();
    const auto event=casePowerButton.poll(pressed,locked,pcConfirmedOn,
                                          safetyBlocked,busy,now);
    if(event==ipmi::CaseButtonEvent::Forward) {
        // The POWER optocoupler is an active-HIGH output (GPIO4 by default).
        digitalWrite(pinConfig.power,HIGH);
        logEvent("CASE PWR: physical switch forwarded");
    } else if(event==ipmi::CaseButtonEvent::Release) {
        // Do not interfere if an emergency/timed action has taken ownership.
        if(!relayActive.load())digitalWrite(pinConfig.power,LOW);
        logEvent((safetyBlocked || (locked && !pcConfirmedOn))?
                 "CASE PWR: hold cancelled by lock/safety":"CASE PWR: physical switch released");
    }
}

// Recovery is serial-only. Web routes do not expose the challenge or secret.
// Credentials and device name are saved as a single validated NVS record.
void beginPasswordReset() {
    const uint32_t now=millis();
    if(otaBusy || relayActive || matterCommandPending || restartAt || lockoutRemaining(now)) {
        passwordResetChallenge.cancel();
        Serial.println("PASSWORD_RESET_BUSY: wait for power/firmware operations");return;
    }
    char challenge[ipmi::PASSWORD_RESET_CODE_LENGTH+1];
    for(unsigned i=0;i<ipmi::PASSWORD_RESET_CODE_LENGTH;++i)
        challenge[i]=ipmi::PASSWORD_RESET_ALPHABET[esp_random()&31];
    challenge[ipmi::PASSWORD_RESET_CODE_LENGTH]=0;
    passwordResetChallenge.begin(now,challenge);
    memset(challenge,0,sizeof(challenge));
    Serial.println("PASSWORD_RESET_REQUESTED: to replace ONLY the dashboard password, type:");
    Serial.printf("PASSWORD CONFIRM %s\n",passwordResetChallenge.code);
    Serial.println("Expires after 60 seconds; wrong confirmation cancels. Send PASSWORD CANCEL to abort.");
}
void confirmPasswordReset(const char *confirmation) {
    if(!passwordResetChallenge.consume(millis(),confirmation)) {
        Serial.println("PASSWORD_RESET_REJECTED: expired or incorrect; start again with PASSWORD RESET");return;
    }
    const uint32_t now=millis();
    portENTER_CRITICAL(&commandMux);
    const bool blocked=otaBusy || relayActive || matterCommandPending || restartAt || lockoutRemaining(now);
    if(!blocked)otaBusy=true;
    portEXIT_CRITICAL(&commandMux);
    if(blocked) {
        Serial.println("PASSWORD_RESET_BUSY: wait for power/firmware operations");return;
    }
    // Load the authoritative saved record, not defaults or stale globals.
    Preferences prefs;
    if(!prefs.begin("ipmi-network",false)) {
        otaBusy=false;
        Serial.println("PASSWORD_RESET_ERROR: NVS storage unavailable");return;
    }
    ipmi::NamedNetworkSettings saved;
    uint8_t bytes[sizeof(saved)]{};
    const size_t length=prefs.getBytesLength("settings");
    const bool loaded=(length==sizeof(ipmi::NetworkSettings) || length==sizeof(saved)) &&
        prefs.getBytes("settings",bytes,length)==length &&
        !ipmi::decodeNetworkRecord(bytes,length,saved,MATTER_DEVICE_NAME);
    memset(bytes,0,sizeof(bytes));
    if(!loaded) {
        prefs.end();otaBusy=false;
        Serial.println("PASSWORD_RESET_ERROR: valid saved credentials not found; no settings changed");return;
    }
    char temporary[ipmi::PASSWORD_RESET_SECRET_LENGTH+1];
    for(unsigned i=0;i<ipmi::PASSWORD_RESET_SECRET_LENGTH;++i)
        temporary[i]=ipmi::PASSWORD_RESET_ALPHABET[esp_random()&31];
    temporary[ipmi::PASSWORD_RESET_SECRET_LENGTH]=0;
    if(const char *error=ipmi::replaceDashboardPassword(saved,temporary)) {
        memset(temporary,0,sizeof(temporary));prefs.end();otaBusy=false;
        Serial.printf("PASSWORD_RESET_ERROR: %s; no settings changed\n",error);return;
    }
    const bool written=prefs.putBytes("settings",&saved,sizeof(saved))==sizeof(saved);
    prefs.end();
    if(written) {
        webUsername=saved.network.webUsername;
        webPassword=temporary;
        configOk=true;
        logEvent("Dashboard password reset through USB serial");
        Serial.println("PASSWORD_RESET_OK: Wi-Fi, Matter pairing, GPIO, LEDs and history unchanged.");
        Serial.printf("Username: %s\nTemporary password: %s\n",webUsername.c_str(),temporary);
        Serial.println("Store this password securely now. It will NOT be displayed again.");
    } else {
        Serial.println("PASSWORD_RESET_ERROR: could not save NVS; old login remains valid");
    }
    otaBusy=false;
    memset(temporary,0,sizeof(temporary));
    memset(&saved,0,sizeof(saved));
}
static bool usbWasConnected = false;
static bool usbTelemetrySeen = false;
static uint32_t lastUsbHelloAt = 0;
#include "NvsDiagnostics.h"
void processSerialLine(char *line) {
    // Application-level identity for Windows USB discovery.  The S3 hardware
    // USB-Serial/JTAG descriptors are fixed and cannot name this sketch.
    if(!strcmp(line,"MINI_IPMI?")) {
        const uint64_t mac=ESP.getEfuseMac();
        Serial.printf("MINI_IPMI_OK|PROTO:1|ID:%08X%04X|V:%s|N:%s\n",
            unsigned(uint32_t(mac>>16)),unsigned(uint16_t(mac)),FIRMWARE_VERSION,DEVICE_NAME);
    } else if(!strcmp(line,"WHO_ARE_YOU?")) {
        Serial.printf("SCARAB_CLIENT_OK|H:%s|V:%s|N:%s\n",identityHash,FIRMWARE_VERSION,DEVICE_NAME);
    } else if(!strcmp(line,"WIFI?") || !strcmp(line,"IP?")) {
        printWifiDiagnostic();
    } else if(!strcmp(line,"MEM?")) {
        printMemoryDiagnostic();
    } else if(!strcmp(line,"NVS?")) {
        printNvsDiagnostic();
    } else if(!strcmp(line,"THERMAL_DATA?")) {
        // Read-only service query. -1 = absent/disabled, -2 = sensor fault.
        // Neither sends a stale numeric temperature.
        const bool enabled=thermalInputsOk && ipmi::thermalProtectionEnabled(thermalConfig);
        Serial.printf("MINI_IPMI_CABLES|V:1|A:%ld|B:%ld\n",
            ipmi::cableTenths(thermalMonitor.probes[0],enabled),
            ipmi::cableTenths(thermalMonitor.probes[1],enabled));
    } else if(!strcmp(line,"THERMAL?")) {
        Serial.printf("THERMAL level=%s, latch=%u, configured_cutoff=%u, phase=%u\n",
           ipmi::thermalLevelName(thermalMonitor.level),unsigned(thermalLatched),
           unsigned(ipmi::thermalAutoShutdown(thermalConfig)),unsigned(thermalCutoffPhase));
        for(unsigned i=0;i<2;++i){
           const auto &v=thermalMonitor.probes[i];
           Serial.printf("THERMAL_%c gpio=%u type=%s ADC=%umV state=%s temp=%.1fC rate=%.1fC/s\n",
               i?'B':'A',unsigned(i?thermalConfig.gpioB:thermalConfig.gpioA),
               ipmi::thermistorName(i?thermalConfig.sensorTypeB:thermalConfig.sensorTypeA),unsigned(v.lastMillivolts),
               ipmi::probeName(v.state),double(v.tempC),double(v.riseCps));
        }
    } else if(!strcmp(line,"SETUP?")) {
        printSetupDiagnostic();
    } else if(!strcmp(line,"SETUP")) {
        requestSetupMode();
    } else if(!strcmp(line,"PASSWORD?")) {
        Serial.println("PASSWORD RESET -> PASSWORD CONFIRM <code> within 60 seconds; PASSWORD CANCEL aborts");
    } else if(!strcmp(line,"PASSWORD RESET")) {
        beginPasswordReset();
    } else if(!strncmp(line,"PASSWORD CONFIRM ",17)) {
        confirmPasswordReset(line+17);
    } else if(!strcmp(line,"PASSWORD CANCEL")) {
        passwordResetChallenge.cancel();Serial.println("PASSWORD_RESET_CANCELLED");
    } else if(!strcmp(line,"MATTER?")) {
        printMatterDiagnostic();
    } else if(!strcmp(line,"MATTER OFF") || !strcmp(line,"MATTER CANCEL")) {
        requestMatterOffSerial();
    } else if(!strncmp(line,"NAME_CPU=",9)) {
        ipmi::copyText(cpuName,sizeof(cpuName),line+9);
    } else if(!strncmp(line,"NAME_GPU=",9)) {
        ipmi::copyText(gpuName,sizeof(gpuName),line+9);
    } else if(!strncmp(line,"NAME_HASH=",10)) {
        const char *p=line+10; bool valid=strlen(p)==8;
        for(size_t i=0;valid && i<8;++i) valid=isxdigit(static_cast<unsigned char>(p[i]));
        if(valid) memcpy(identityHash,p,9);
    } else if(!strncmp(line,"FW_",3)) {
        Serial.println("FW_ERR:UNSUPPORTED_USE_USB_FLASHER");
    } else if(!strncmp(line,"IMG_",4)) {
        Serial.println("IMG_ERR:UNSUPPORTED");
    } else if(!strncmp(line,"CPU:",4)) {
        if(!ipmi::parseTelemetry(line,millis(),telemetry)) ++rejectedPackets;
        else usbTelemetrySeen = true;
    }
}
// Passive USB discovery: no command needs to be sent to unknown COM devices.
// This is only transmitted while a host has opened the hardware CDC port.
// Keep announcements small and stop once telemetry arrives on this session.
void pollUsbHello(uint32_t now) {
    const bool connected = Serial.isConnected();
    if (!connected) {
        usbWasConnected = false;
        usbTelemetrySeen = false;
        return;
    }
    if (!usbWasConnected) {
        usbWasConnected = true;
        usbTelemetrySeen = false;
        lastUsbHelloAt = now - 1200U;
    }
    if (!usbTelemetrySeen && uint32_t(now-lastUsbHelloAt) >= 1000U) {
        const uint64_t mac = ESP.getEfuseMac();
        Serial.printf("MINI_IPMI_HELLO|PROTO:1|ID:%08X%04X|V:%s|N:%s\n",
            unsigned(uint32_t(mac >> 16)), unsigned(uint16_t(mac)), FIRMWARE_VERSION, DEVICE_NAME);
        lastUsbHelloAt = now;
    }
}

void pollSerial() {
    uint32_t now=millis();
    if(uint32_t(now-serialLastByte)>2000) serialLines.reset();
    // Bound work per loop so a serial flood cannot starve network/PLED work.
    unsigned budget=1024;
    while(budget-- && Serial.available()) {
        serialLastByte=millis();
        if(char *line=serialLines.push(char(Serial.read()))) processSerialLine(line);
    }
}

String jsonText(const char *value) {
    String out="\"";
    while(*value) {
        unsigned char c=*value++;
        if(c=='"' || c=='\\') {out+='\\';out+=char(c);}
        else if(c>=32 && c!=127) out+=char(c);
    }
    out+='"';return out;
}
ipmi::FeedbackStatus currentFeedback(uint32_t now) {
    // Thermal alarms outrank identifying, ordinary power feedback and maintenance.
    if(thermalLatched || thermalMonitor.level==ipmi::ThermalLevel::Critical)
        return {ipmi::FeedbackState::ThermalCritical,{255,0,0},true};
    if(thermalMonitor.level==ipmi::ThermalLevel::Fault)
        return {ipmi::FeedbackState::ThermalFault,{255,0,180},true};
    if(thermalMonitor.level==ipmi::ThermalLevel::Warning)
        return {ipmi::FeedbackState::ThermalWarning,{255,185,0},true};
    return ipmi::applyStatusColours(ipmi::feedbackStatus(restartAt!=0,otaBusy,
        relayActive || ipmi::recentAction(haveAction,now,lastAction),
        WiFi.status()==WL_CONNECTED,matterStarted || matterInPairingBoot(),
        matterOperational.load(),telemetry.fresh(now,TELEMETRY_TIMEOUT_MS),
        setupActive,hardwareState(now)),colourConfig);
}
String jsonValue(float v) {return isfinite(v) && v>=0?String(v,2):String("null");}
void noCache() {
    server.sendHeader("Cache-Control","no-store");
    server.sendHeader("X-Content-Type-Options","nosniff");
    server.sendHeader("X-Frame-Options","DENY");
}
bool authorised() {
    noCache();
    if(!configOk) {server.send(503,"text/plain","Web login not configured. Close the USB sensor service and send SETUP? in Serial Monitor to obtain setup Wi-Fi details.");return false;}
    if(!server.authenticate(webUsername.c_str(),webPassword.c_str())) {
        server.requestAuthentication();return false;
    }
    return true;
}
bool mutationHeaderOk() {return server.header("X-Mini-IPMI")=="1";}
void apiError(int code, const char *msg) {
    server.send(code,"application/json",String("{\"error\":")+jsonText(msg)+"}");
}
void sendStatus() {
    if(!authorised()) return;
    uint32_t now=millis(); bool fresh=telemetry.fresh(now,TELEMETRY_TIMEOUT_MS);
    auto hw=hardwareState(now);
    const auto feedback=currentFeedback(now);
    String out;out.reserve(2600);
    out="{\"firmware\":"+jsonText(FIRMWARE_VERSION)+",\"device\":"+jsonText(deviceName.c_str());
    out+=",\"hardware\":"+jsonText(ipmi::powerName(hw));
    out+=",\"status_text\":"+jsonText(ipmi::feedbackName(feedback.state));
    out+=",\"status_state\":"+String(static_cast<unsigned>(feedback.state));
    out+=",\"status_rgb\":["+String(feedback.color.r)+","+String(feedback.color.g)+","+String(feedback.color.b)+"]";
    out+=",\"pled_enabled\":"+String(ENABLE_PLED?"true":"false");
    auto hdd=hddSnapshot();
    out+=",\"hdd_enabled\":"+String(ENABLE_HDD_LED?"true":"false");
    out+=",\"hdd_percent\":"+(hdd.valid?jsonValue(hdd.percent):String("null"));
    out+=",\"hdd_pulses\":"+(hdd.valid?String(hdd.pulses):String("null"));
    out+=",\"hdd_window_ms\":"+(hdd.valid?String(hdd.windowUs/1000.0f,2):String("null"));
    out+=",\"matter_enabled\":"+String(matterOperational.load()?"true":"false");
    out+=",\"matter_supported\":"+String(ENABLE_MATTER?"true":"false");
    out+=",\"matter_started\":"+String(matterStarted?"true":"false");
    out+=",\"matter_paired\":"+String(matterOperational.load()?"true":"false");
    out+=",\"matter_control_enabled\":"+String(matterOperational.load() && ENABLE_MATTER_POWER_CONTROL && ENABLE_POWER_CONTROL && ENABLE_PLED && !setupActive?"true":"false");
    out+=",\"maintenance\":"+String(otaBusy || restartAt?"true":"false");
    out+=",\"matter_recovery_exposed\":"+String(EXPOSE_MATTER_RECOVERY?"true":"false");
    appendMemoryJson(out);
    out+=",\"agent\":"+String(fresh?"true":"false");
    out+=",\"telemetry_age_ms\":"+(telemetry.received?String(uint32_t(now-telemetry.lastUpdate)):String("null"));
    char uptimeText[24];snprintf(uptimeText,sizeof(uptimeText),"%llu",static_cast<unsigned long long>(controllerUptimeMs/1000));
    out+=",\"uptime_s\":"+String(uptimeText);
    out+=",\"wifi_rssi\":"+String(WiFi.RSSI())+",\"ip\":"+jsonText(lastIp);
    out+=",\"cpu_name\":"+jsonText(cpuName)+",\"gpu_name\":"+jsonText(gpuName);
    out+=",\"cpu_load\":"+jsonValue(telemetry.cpuLoad)+",\"cpu_temp\":"+jsonValue(telemetry.cpuTemp);
    out+=",\"gpu_load\":"+jsonValue(telemetry.gpuLoad)+",\"gpu_temp\":"+jsonValue(telemetry.gpuTemp);
    out+=",\"ram_used\":"+jsonValue(telemetry.ramUsed)+",\"ram_total\":"+jsonValue(telemetry.ramTotal);
    out+=",\"vram_used\":"+jsonValue(telemetry.vramUsed)+",\"vram_total\":"+jsonValue(telemetry.vramTotal);
    out+=",\"net_down\":"+jsonValue(telemetry.netDown)+",\"net_up\":"+jsonValue(telemetry.netUp);
    out+=",\"net_type\":"+jsonText(telemetry.netType)+",\"net_speed\":"+jsonText(telemetry.netSpeed);
    out+=",\"thermal_level\":"+jsonText(ipmi::thermalLevelName(thermalMonitor.level));
    out+=",\"thermal_latched\":"+String(thermalLatched?"true":"false");
    out+=",\"pc_lock\":"+String(manualPcLocked?"true":"false");
    out+=",\"psu_trip\":"+String(psuTripRequested()?"true":"false");
    out+=",\"psu_trip_gpio\":"+String(PSU_TRIP_GPIO);
    out+=",\"psu_trip_storage_failed\":"+String(psuTripStorageFailed?"true":"false");
    out+=",\"thermal_pin_conflict\":"+String(!thermalInputsOk?"true":"false");
    out+=",\"thermal_auto_shutdown\":"+String(ipmi::thermalAutoShutdown(thermalConfig)?"true":"false");
    out+=",\"thermal_enabled\":"+String(ipmi::thermalProtectionEnabled(thermalConfig)?"true":"false");
    out+=",\"thermal_latch_save_failed\":"+String(thermalLatchStorageFailed?"true":"false");
    out+=",\"thermal_phase\":"+String(static_cast<unsigned>(thermalCutoffPhase));
    out+=",\"thermal_sensors\":[";
    for(unsigned i=0;i<2;++i){
        if(i)out+=',';
        const auto &probe=thermalMonitor.probes[i];
        out+="{\"gpio\":"+String(i?thermalConfig.gpioB:thermalConfig.gpioA)+
             ",\"millivolts\":"+String(probe.lastMillivolts)+
             ",\"state\":"+jsonText(ipmi::probeName(probe.state))+
             ",\"temp_c\":"+(probe.state==ipmi::ProbeState::Active?jsonValue(probe.tempC):String("null"))+
             ",\"rise_cps\":"+(probe.state==ipmi::ProbeState::Active?jsonValue(probe.riseCps):String("null"))+"}";
    }
    out+="]";
    out+=",\"relays_enabled\":"+String(ENABLE_RELAYS && !setupActive?"true":"false");
    out+=",\"relay_active\":"+String(relayActive?"true":"false");
    out+=",\"case_power_input\":"+String(casePowerInputReady?"true":"false");
    out+=",\"case_power_pressed\":"+String(casePowerInputReady && casePowerButton.pressed()?"true":"false");
    out+=",\"case_power_forwarding\":"+String(casePowerInputReady && casePowerButton.forwarding()?"true":"false");
    out+=",\"lockout_ms\":"+String(lockoutRemaining(now));
    out+=",\"rejected_packets\":"+String(rejectedPackets)+",\"ota_available\":false,\"usb_update\":true,\"flash_layout\":\"ipmi-single-v1\"}";
    server.send(200,"application/json",out);
}
void sendEvents() {
    if(!authorised()) return;
    ipmi::Event snapshot[32];
    portENTER_CRITICAL(&eventMux);const unsigned count=eventLog.snapshot(snapshot);portEXIT_CRITICAL(&eventMux);
    // Snapshot remains in internal stack RAM: EventLog is shared under a
    // cross-core critical section. Release its lock before network sends.
    JsonChunks<decltype(server)> json(server);json.append(String("["));
    for(unsigned i=0;i<count;++i) {
        const auto &e=snapshot[i];
        json.append(String(i?",":"")+"{\"uptime_s\":"+String(e.seconds)+",\"message\":"+jsonText(e.text)+"}");
    }
    json.append(String("]"));json.finish();
}
void writePowerHistory(ipmi::HistoryKind kind,const char *detail,uint32_t session=0);
struct ActionResult {int code;const char *error;bool changed;};
ActionResult runPowerAction(const char *action,const char *source,bool idempotent=false) {
    uint32_t now=millis();pollPled(now);
    if(psuTripRequested() && (!strcmp(action,"on") || !strcmp(action,"reset")))
        return {423,thermalLatched?
          "Thermal emergency lockout: inspect connector and clear alarm while PC is off":
          "PC is locked: unlock the PSU interlock before powering on or resetting",false};
    if(thermalCutoffPhase==ThermalCutoffPhase::ResetPulse ||
       thermalCutoffPhase==ThermalCutoffPhase::HoldingPower)
        return {423,"Thermal emergency shutdown underway",false};
    if(setupActive)return {423,"Finish network setup before using power controls",false};
    if(otaBusy)return {423,"Firmware update or maintenance in progress",false};
    if(!strcmp(source,"Web") && matterCommandPending)return {409,"Matter command queued",false};
    auto decision=ipmi::powerDecision(action,hardwareState(now),ENABLE_POWER_CONTROL && ENABLE_PLED,
                                     relayActive || casePowerButton.forwarding() || lockoutRemaining(now),idempotent);
    switch(decision) {
        case ipmi::PowerDecision::Disabled:return {423,"Power control disabled or PLED sensing unavailable",false};
        case ipmi::PowerDecision::Unstable:return {409,"Motherboard power state is not stable",false};
        case ipmi::PowerDecision::Busy:return {409,"Previous action still in its cooldown period",false};
        case ipmi::PowerDecision::Mismatch:return {409,"Action does not match motherboard power state",false};
        case ipmi::PowerDecision::NoChange:return {200,nullptr,false};
        case ipmi::PowerDecision::Pulse:break;
    }
    unsigned pin=!strcmp(action,"reset")?pinConfig.reset:pinConfig.power;
    unsigned ms=!strcmp(action,"forceoff")?FORCE_OFF_MS:(!strcmp(action,"reset")?RESET_TAP_MS:POWER_TAP_MS);
    if(!pulseRelay(pin,ms))return {503,"Could not arm output release timer",false};
    activeActionKind=!strcmp(action,"reset")?ActionKind::Reset:(!strcmp(action,"forceoff")?ActionKind::ForceOff:ActionKind::Power);
    lastAction=now;haveAction=true;
    char outcome[40];snprintf(outcome,sizeof(outcome),"accepted; button held %u ms",ms);
    logControlRequest(source,action,outcome);
    writePowerHistory(!strcmp(action,"reset")?ipmi::HistoryKind::Reset:
                      !strcmp(action,"forceoff")?ipmi::HistoryKind::ForceOff:ipmi::HistoryKind::Power,source);
    return {202,nullptr,true};
}
void powerAction(const char *action) {
    if(!authorised())return;
    if(!mutationHeaderOk()){logControlRequest("Web",action,"refused: missing request header");apiError(403,"Missing control request header");return;}
    if((!strcmp(action,"reset") || !strcmp(action,"forceoff")) && server.header("X-Confirm")!="YES") {
        logControlRequest("Web",action,"refused: confirmation required");apiError(400,"Confirmation required");return;
    }
    auto result=runPowerAction(action,"Web");
    if(result.error){logControlRequest("Web",action,result.error);apiError(result.code,result.error);return;}
    if(!result.changed)logControlRequest("Web",action,"no change: power already matches");
    server.send(result.code,"application/json","{\"accepted\":true}");
}

#include "MatterTrace.h"
#include "MatterQrIdentity.h"
#include "MatterControl.h"
#include "MatterLifecycle.h"
#include "MatterResetWeb.h"

#include "HistoryPartition.h"
#include "PowerHistoryWeb.h"
#include "HistoryClearWeb.h"
#include "NvsUsageWeb.h"
bool freshPinInstallation() {
    // A configured older device may never have saved GPIO settings. A missing
    // pin record alone is NOT permission to energise a newly assigned output.
    const char *names[]={"ipmi-pins","ipmi-network","ipmi-thermal","ipmi-matter","ipmi-colours","ipmi-history"};
    for(const char *ns:names) {
        nvs_handle_t handle;
        const esp_err_t result=nvs_open(ns,NVS_READONLY,&handle);
        if(result==ESP_OK){nvs_close(handle);return false;}
        if(result!=ESP_ERR_NVS_NOT_FOUND)return false;
    }
    return true;
}
#include "SettingsWeb.h"
#include "ThermalWeb.h"
#include "PcLockWeb.h"
#include "ColoursWeb.h"
#include "ConfigBackupWeb.h"
#include "NetworkSetup.h"
#include "NetworkStartup.h"
#include "DeviceNameWeb.h"
#include "HardwareStatusWeb.h"

void setupWeb() {
    if(webStarted)return;
    webStarted=true;
    const char *headers[]={"X-Mini-IPMI","X-Confirm"};server.collectHeaders(headers,2);
    server.on("/",HTTP_GET,[](){if(setupActive && server.client().localIP()==WiFi.softAPIP())showSetupPage();else if(authorised())sendGzipHtml(server,DASHBOARD_HTML_GZ,sizeof(DASHBOARD_HTML_GZ));});
    server.on("/setup",HTTP_GET,showSetupPage);
    server.on("/api/setup",HTTP_POST,saveNetworkSettings);
    server.on("/api/device-name",HTTP_GET,sendDeviceName);
    server.on("/api/device-name",HTTP_POST,saveDeviceName);
    server.on("/api/status",HTTP_GET,sendStatus);
    server.on("/api/hardware",HTTP_GET,sendHardwareStatus);
    // Minimal authenticated probe: no HTML, configuration reads or JSON allocation.
    server.on("/api/health",HTTP_GET,[](){if(authorised())server.send(200,"text/plain","OK");});
    server.on("/settings",HTTP_GET,[](){if(authorised())sendGzipHtml(server,SETTINGS_HTML_GZ,sizeof(SETTINGS_HTML_GZ));});
    server.on("/api/settings",HTTP_GET,sendSettings);
    server.on("/api/settings",HTTP_POST,saveSettings);
    server.on("/api/thermal",HTTP_GET,sendThermalSettings);
    server.on("/api/thermal",HTTP_POST,saveThermalSettings);
    server.on("/api/thermal/clear",HTTP_POST,clearThermalAlarm);
    server.on("/api/pc-lock/on",HTTP_POST,[](){setManualPcLock(true);});
    server.on("/api/pc-lock/off",HTTP_POST,[](){setManualPcLock(false);});
    server.on("/api/colours",HTTP_GET,sendColours);
    server.on("/api/colours",HTTP_POST,saveColours);
    server.on("/api/events",HTTP_GET,sendEvents);
    server.on("/api/power-history",HTTP_GET,sendPowerHistory);
    server.on("/api/power-history.csv",HTTP_GET,sendPowerHistoryCsv);
    server.on("/api/power-history/clear",HTTP_POST,clearPowerHistoryWeb);
    server.on("/api/nvs",HTTP_GET,sendNvsUsage);
    server.on("/api/config/export",HTTP_GET,sendConfigBackup);
    server.on("/api/config/import",HTTP_POST,importConfigBackup);
    server.on("/api/power/on",HTTP_POST,[](){powerAction("on");});
    server.on("/api/power/shutdown",HTTP_POST,[](){powerAction("shutdown");});
    server.on("/api/power/forceoff",HTTP_POST,[](){powerAction("forceoff");});
    server.on("/api/reset",HTTP_POST,[](){powerAction("reset");});
    server.on("/api/matter",HTTP_GET,sendMatterStatus);
    server.on("/api/matter/prepare",HTTP_POST,prepareMatterPairing);
    server.on("/api/matter/start",HTTP_POST,startMatterPairing);
    server.on("/api/matter/disable",HTTP_POST,disableMatterWeb);
    server.on("/api/matter/reset",HTTP_POST,requestMatterReset);
    server.onNotFound([](){if(authorised())apiError(404,"Not found");});
    server.begin();
}
void pollWifi(uint32_t now) {
    static bool wasConnected=false;
    bool connected=WiFi.status()==WL_CONNECTED;
    if(connected && !wasConnected) {
        ipmi::copyText(lastIp,sizeof(lastIp),WiFi.localIP().toString().c_str());
        String text=String("Wi-Fi connected: ")+lastIp;logEvent(text.c_str());
        configTime(0,0,"pool.ntp.org","time.cloudflare.com"); // UTC, asynchronous SNTP
        // Matter owns mDNS; don't initialise a second mDNS responder.
    } else if(!connected && wasConnected)logEvent("Wi-Fi disconnected");
    wasConnected=connected;
    if(wifiConfigOk && !setupActive && !connected && uint32_t(now-wifiAttempt)>=WIFI_RETRY_MS && !relayActive)startWifiAttempt(now);
}
void setup() {
    loadPinSettings();
    loadThermalSettings();
    // Only enable the saved, validated case switch input.
    casePowerInputReady=ENABLE_CASE_POWER_INPUT && casePowerPinAvailable(pinConfig);

    // Restore the saved lock/thermal latch in the GPIO output register *before*
    // enabling GPIO10. The external 10k pulldown still releases the relay
    // while the ESP32 is in reset; firmware cannot change that hardware gap.
    initialisePsuTripOutput();
    loadStatusColours();
    configureHistoryPartition();
    loadPowerHistory();
    outputLowMask=ipmi::pinMaskLow(pinConfig.power)|ipmi::pinMaskLow(pinConfig.reset);
    outputHighMask=ipmi::pinMaskHigh(pinConfig.power)|ipmi::pinMaskHigh(pinConfig.reset);
    REG_WRITE(GPIO_OUT_W1TC_REG,outputLowMask);
    REG_WRITE(GPIO_OUT1_W1TC_REG,outputHighMask);
    pinMode(pinConfig.power,OUTPUT);digitalWrite(pinConfig.power,LOW);
    pinMode(pinConfig.reset,OUTPUT);digitalWrite(pinConfig.reset,LOW);
    if(casePowerInputReady)pinMode(pinConfig.casePower,INPUT_PULLUP);
    releaseTimer=timerBegin(1000000);
    if(releaseTimer){timerAttachInterrupt(releaseTimer,releaseOutputs);timerStop(releaseTimer);}
    Serial.begin(115200);previousTick=millis();
    Serial.printf("HISTORY_PARTITION: %s ready=%s write=%s\n",historyDedicated?"ipmi_hist":"nvs",historyPartitionReady?"yes":"no",historyWriteHealthy?"yes":"no");
    Serial.printf("MEM_HISTORY: location=%s bytes=%u\n",historyRamLocation(),historyRamBytes());
    startThermalInputs();
    // Transistor gate/base drive: default LOW, never drive a case LED directly
    // from the motherboard PLED header. Pin 0 means no case LED driver fitted.
    if(pinConfig.casePled) {
        REG_WRITE(GPIO_OUT_W1TC_REG,ipmi::pinMaskLow(pinConfig.casePled));
        REG_WRITE(GPIO_OUT1_W1TC_REG,ipmi::pinMaskHigh(pinConfig.casePled));
        pinMode(pinConfig.casePled,OUTPUT);digitalWrite(pinConfig.casePled,LOW);
        previousCaseLedOn=false;
    }
    if(ENABLE_PLED) {
        pinMode(pinConfig.pled,INPUT_PULLUP);
        pledRaw=pledStable=digitalRead(pinConfig.pled)==(PLED_ACTIVE_LOW?LOW:HIGH);
        pledRawSince=pledStableSince=pledLastPoll=millis();
    }
    logEvent("Controller started; power outputs OFF");
    if(ENABLE_CASE_POWER_INPUT && pinConfig.casePower && !casePowerInputReady)
        logEvent("CASE PWR GPIO CONFLICT: input disabled; check saved pin mapping");
    writePowerHistory(ipmi::HistoryKind::Boot,"Controller startup");
    pollFeedback(millis());
    loadNetworkSettings();
    loadMatterBoot();
    loadMatterQrIdentity();
    const auto *running=esp_ota_get_running_partition();
    cacheFirmwareUsage(running);
    startHdd();
    if(!configOk || !wifiConfigOk || setupRequestedAtBoot) {
        matterBootIntent=ipmi::MatterIntent::Disabled;startSetupAccessPoint();
    } else if(!startNormalNetwork()) {
        matterBootIntent=ipmi::MatterIntent::Disabled;startSetupAccessPoint();
    }
    // Pairing boots never register routes or start a TCP listener. A paired
    // normal boot starts HTTP only after Matter confirms a retained fabric.
    if(!matterBootPending()) {
        // Web-only boots never start Bluetooth or Matter. The pinned Arduino
        // core can return reserved BLE memory until reboot; pairing is always
        // a separate boot, so a BLE fallback starts with fresh radio memory.
#if defined(CONFIG_BT_CONTROLLER_ENABLED) && CONFIG_BT_CONTROLLER_ENABLED
        printWebHeapDiagnostic("before web-only BLE release");
        const bool released=btMemRelease(BT_MODE_BLE);
        Serial.printf("[MATTER] web-only BLE memory release: %s\n",released?"OK":"unavailable");
        printWebHeapDiagnostic("after web-only BLE release");
#endif
        setupWeb();
    }
    pollFeedback(millis());
}
void loop() {
    uint32_t now=millis();
    if(restartAt) {
        pollMatterTrace(now);
        pollFeedback(now);
        if(int32_t(now-restartAt)>=0) {relaysOff();if(clearFeedbackOnRestart)clearFeedback();ESP.restart();}
        delay(1);return;
    }
    controllerUptimeMs+=uint32_t(now-previousTick);previousTick=now;
    pollMatterReset(now);
    pollPled(now);pollCasePowerButton(now);
    pollSerial();pollUsbHello(now);pollThermal(now);pollThermalCutoff(now);refreshMatterGate();processMatterCommands();pollMatterPublish();
    static bool lastFresh=false;
    bool fresh=telemetry.fresh(millis(),TELEMETRY_TIMEOUT_MS);
    if(fresh!=lastFresh) {
        logEvent(fresh?"PC telemetry available":"PC telemetry stale");
        // Rate-limit only the persistent telemetry diagnostics in case the USB
        // agent repeatedly connects/disconnects. Live RAM events remain intact.
        static uint32_t lastTelemetryHistoryAt=0;
        if(!lastTelemetryHistoryAt || uint32_t(now-lastTelemetryHistoryAt)>=60000U) {
            writePowerHistory(fresh?ipmi::HistoryKind::ScarabOn:ipmi::HistoryKind::ScarabLost,
                              fresh?"Fresh telemetry received":"Telemetry timeout");
            lastTelemetryHistoryAt=now?now:1;
        }
        lastFresh=fresh;
    }
    static ipmi::PowerState previousPower=ipmi::PowerState::Unknown;
    auto state=hardwareState(now);
    if(state!=previousPower) {
        String text=String("PLED state: ")+ipmi::powerName(state);logEvent(text.c_str());previousPower=state;
    }
    trackPcPower(now,state,fresh);
    pollWifi(now);
    pollMatterLifecycle(millis());
    pollMatterTrace(millis());
    if(webStarted && (setupActive || WiFi.status()==WL_CONNECTED))server.handleClient();
    pollFeedback(millis());
    delay(1);
}

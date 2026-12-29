#pragma once
#include <esp_log.h>
#include <stdarg.h>
#include "MatterTraceBuffer.h"

// Preview-only diagnostic sink. Never print to USB, allocate a String, or
// wait for the host in a Matter callback. This is SDK text, not decrypted
// packet capture. Logs may contain device identifiers or setup material.
ipmi::MatterTraceBuffer<1536> matterTraceBuffer;
portMUX_TYPE matterTraceMux=portMUX_INITIALIZER_UNLOCKED;
std::atomic<bool> matterTraceActive{false};
vprintf_like_t matterTracePrevious=nullptr;
const char* const matterTraceTags[]={
    "chip[EM]","chip[IM]","chip[SC]","chip[DMG]","chip[DIS]","chip[SVR]","chip[DL]","chip[ZCL]","esp_matter_core","esp_matter_attribute"
};
esp_log_level_t matterTraceOldLevels[sizeof(matterTraceTags)/sizeof(matterTraceTags[0])];

void enqueueMatterTrace(const char *line,size_t count,size_t reserve=0) {
    if(!matterTraceActive.load())return;
    portENTER_CRITICAL(&matterTraceMux);
    matterTraceBuffer.push(line,count,reserve);
    portEXIT_CRITICAL(&matterTraceMux);
}
int matterTraceVprintf(const char *format,va_list args) {
    if(!matterTraceActive.load())return 0;
    char line[256];
    const int prefixLen=snprintf(line,sizeof(line),"[MATTER SDK] t=%lu ",static_cast<unsigned long>(millis()));
    if(prefixLen<0 || size_t(prefixLen)>=sizeof(line)-2)return 0;
    const size_t offset=static_cast<size_t>(prefixLen);
    // Leave room for newline and NUL. Truncate long SDK lines deliberately.
    const int count=vsnprintf(line+offset,sizeof(line)-offset-1,format,args);
    if(count<0)return count;
    size_t n=offset+size_t(count);
    if(n>=sizeof(line)-1)n=sizeof(line)-2;
    if(!n || line[n-1]!='\n')line[n++]='\n';
    enqueueMatterTrace(line,n,384); // Leave room for lifecycle events.
    return count;
}
void traceMatterNote(const char* note) {
    if(!matterTraceActive.load())return;
    char line[128];
    int len=snprintf(line,sizeof(line),"[MATTER EVENT] t=%lu %s\n",static_cast<unsigned long>(millis()),note);
    if(len>0)enqueueMatterTrace(line,size_t(len)<sizeof(line)?size_t(len):sizeof(line)-1);
}
void traceMatterFabricProbe(bool fabric,bool disarmed) {
    char note[80];snprintf(note,sizeof(note),"retained fabric=%s failsafe-disarmed=%s",fabric?"yes":"no",disarmed?"yes":"no");
    traceMatterNote(note);
}
void traceMatterEvent(matterEvent_t event) {
    if(!matterTraceActive.load())return;
    const char *name;
    // Enum names verified against the pinned Arduino-ESP32 3.3.12 Matter.h.
    switch(event) {
    case MATTER_COMMISSIONING_SESSION_STARTED:name="commissioning session started";break;
    case MATTER_COMMISSIONING_SESSION_STOPPED:name="commissioning session stopped";break;
    case MATTER_COMMISSIONING_WINDOW_OPEN:name="commissioning window opened";break;
    case MATTER_COMMISSIONING_WINDOW_CLOSED:name="commissioning window closed";break;
    case MATTER_COMMISSIONING_COMPLETE:name="CommissioningComplete";break;
    case MATTER_FAIL_SAFE_TIMER_EXPIRED:name="fail-safe timer expired";break;
    case MATTER_FABRIC_COMMITTED:name="fabric committed";break;
    case MATTER_FABRIC_UPDATED:name="fabric updated";break;
    case MATTER_FABRIC_WILL_BE_REMOVED:name="fabric will be removed";break;
    case MATTER_FABRIC_REMOVED:name="fabric removed";break;
    case MATTER_SECURE_SESSION_ESTABLISHED:name="secure session established (PASE/CASE)";break;
    case MATTER_DNSSD_INITIALIZED:name="DNS-SD initialised";break;
    case MATTER_DNSSD_RESTART_NEEDED:name="DNS-SD restart needed";break;
    case MATTER_WIFI_CONNECTIVITY_CHANGE:name="Wi-Fi connectivity change";break;
    case MATTER_INTERNET_CONNECTIVITY_CHANGE:name="IP connectivity change";break;
    case MATTER_INTERFACE_IP_ADDRESS_CHANGED:name="interface IP address changed";break;
    case MATTER_OPERATIONAL_NETWORK_STARTED:name="operational network started";break;
    case MATTER_OPERATIONAL_NETWORK_ENABLED:name="operational network enabled";break;
    case MATTER_SERVER_READY:name="server ready";break;
    case MATTER_BLE_DEINITIALIZED:name="BLE deinitialised";break;
    case MATTER_CHIPOBLE_CONNECTION_ESTABLISHED:name="BLE connection established";break;
    case MATTER_CHIPOBLE_CONNECTION_CLOSED:name="BLE connection closed";break;
    default:name="other event";break;
    }
    char note[100];snprintf(note,sizeof(note),"id=0x%04x %s",unsigned(event),name);
    traceMatterNote(note);
}
void startMatterTrace() {
    if(!ENABLE_MATTER_SERIAL_TRACE || matterTraceActive.load())return;
    matterTraceActive.store(true);
    matterTracePrevious=esp_log_set_vprintf(matterTraceVprintf);
    for(size_t i=0;i<sizeof(matterTraceTags)/sizeof(matterTraceTags[0]);++i) {
        matterTraceOldLevels[i]=esp_log_level_get(matterTraceTags[i]);
        esp_log_level_set(matterTraceTags[i],ESP_LOG_DEBUG);
    }
    Serial.println("[MATTER] USB diagnostic trace enabled (SDK compiled log levels + commissioning events)");
}
void stopMatterTrace() {
    if(!matterTraceActive.load())return;
    for(size_t i=0;i<sizeof(matterTraceTags)/sizeof(matterTraceTags[0]);++i)
        esp_log_level_set(matterTraceTags[i],matterTraceOldLevels[i]);
    esp_log_set_vprintf(matterTracePrevious);
    matterTraceActive.store(false);
}
void pollMatterTrace(uint32_t now) {
    // Keep diagnostics on throughout pairing/settling. In paired normal mode
    // also capture the startup and first minute after enabling the web server.
    if(matterTraceActive.load() && ((!matterBootPending()) ||
        (!matterInPairingBoot() && matterOperational.load() &&
         uint32_t(now-matterOperationalAt)>=60000U))) {
        traceMatterNote("diagnostic window ended");
        stopMatterTrace();
    }
    if(!ENABLE_MATTER_SERIAL_TRACE)return;
    portENTER_CRITICAL(&matterTraceMux);
    const bool pending=matterTraceBuffer.pending();
    portEXIT_CRITICAL(&matterTraceMux);
    if(!pending || !Serial)return;
    const int available=Serial.availableForWrite();
    if(available<64)return;
    char chunk[128];
    const size_t limit=available<int(sizeof(chunk))?size_t(available):sizeof(chunk);
    portENTER_CRITICAL(&matterTraceMux);
    const size_t count=matterTraceBuffer.peek(chunk,limit);
    const uint32_t dropped=matterTraceBuffer.takeDropped();
    portEXIT_CRITICAL(&matterTraceMux);
    if(count) {
        const size_t written=Serial.write(reinterpret_cast<const uint8_t*>(chunk),count);
        portENTER_CRITICAL(&matterTraceMux);
        matterTraceBuffer.consume(written);
        portEXIT_CRITICAL(&matterTraceMux);
    }
    if(dropped)Serial.printf("\n[MATTER] trace buffer overflow: %lu entries dropped\n",static_cast<unsigned long>(dropped));
}

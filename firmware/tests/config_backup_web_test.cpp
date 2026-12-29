#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <map>
#include "../MiniIPMIMatter/PinSettings.h"
#include "../MiniIPMIMatter/ThermalProtection.h"
#include "../MiniIPMIMatter/StatusColours.h"
#include "../MiniIPMIMatter/DeviceSettings.h"
struct String:std::string {
    using std::string::string;using std::string::operator=;
    String(std::string s):std::string(s){}String(unsigned u):std::string(std::to_string(u)){}
};
#define portENTER_CRITICAL(x) ((void)(x))
#define portEXIT_CRITICAL(x) ((void)(x))
int commandMux=0;
ipmi::PinSettings pinConfig;
ipmi::ThermalSettings thermalConfig;
ipmi::StatusColours colourConfig;
String deviceName="Gaming PC",wifiSsid="TestSSID",wifiPassword="wifi-pass-123",webUsername="admin",webPassword="secret-password-123";
bool loggedIn=true,headersOk=true,setupActive=false,configOk=true,wifiConfigOk=true;
bool otaBusy=false,relayActive=false,matterCommandPending=false,clearFeedbackOnRestart=false;
unsigned cooldown=0,relayStops=0,pollCalls=0,published=0,logs=0;
uint32_t restartAt=0;
uint32_t millis(){return 42;}
unsigned lockoutRemaining(uint32_t){return cooldown;}
bool authorised(){return loggedIn;}
bool mutationHeaderOk(){return headersOk;}
void relaysOff(){++relayStops;}
void stopHdd(){}void startHdd(){}
void pollFeedback(uint32_t){++pollCalls;}
void pollMatterPublish(bool b){assert(b);++published;}
void logEvent(const char*){++logs;}
String jsonText(const char *s){return String("\"")+s+"\"";}
struct Server {
    std::vector<std::pair<String,String>> fields;
    String confirm="YES",body;
    int code=0;std::map<std::string,std::string> responseHeaders;
    int args(){return int(fields.size());}
    String argName(int index){return fields.at(index).first;}
    String arg(const char* key){for(const auto &f:fields)if(f.first==key)return f.second;return "";}
    String arg(const String &key){return arg(key.c_str());}
    String header(const char*){return confirm;}
    void sendHeader(const char* key,const char* value){responseHeaders[key]=value;}
    void send(int c,const char*,String content){code=c;body=content;}
}server;
void apiError(int code,const char *detail){server.code=code;server.body=detail;}
std::map<std::string,std::vector<uint8_t>> blobs;
std::string failNamespace;
struct Preferences {
    std::string ns;
    bool begin(const char *n,bool){ns=n;return true;}
    size_t putBytes(const char *,const void *data,size_t length){
        if(ns==failNamespace){failNamespace="";return 0;}
        const auto *bytes=static_cast<const uint8_t*>(data);
        blobs[ns]=std::vector<uint8_t>(bytes,bytes+length);return length;
    }
    void end(){}
};
#include "../MiniIPMIMatter/ConfigBackupWeb.h"
void reset(){
    pinConfig=ipmi::PinSettings{};colourConfig=ipmi::StatusColours{};thermalConfig=ipmi::ThermalSettings{};
    deviceName="Gaming PC";server=Server{};blobs.clear();failNamespace="";
    loggedIn=headersOk=configOk=wifiConfigOk=true;setupActive=false;
    otaBusy=relayActive=matterCommandPending=clearFeedbackOnRestart=false;
    cooldown=restartAt=relayStops=pollCalls=published=logs=0;
    server.fields={{"format","pc-mini-ipmi-config"},{"version","3"},{"device_name","Streamer PC"}};
    const unsigned vals[]={0,4,5,6,7,21,0,8,0,9,16,2};
    for(unsigned i=0;i<12;++i)server.fields.push_back({BACKUP_FIELDS[i],String(vals[i])});
    for(unsigned i=0;i<9;++i)server.fields.push_back({String("state_")+String(i),String(unsigned(colourConfig.choices[i]))});
}
void expectError(int expected){importConfigBackup();assert(server.code==expected && restartAt==0 && !blobs.count("ipmi-network"));}
int main(){
    reset();sendConfigBackup();assert(server.code==200);
    assert(server.body.find("\"version\":6")!=std::string::npos);
    assert(server.body.find("\"thermal\":{")!=std::string::npos);
    assert(server.body.find("\"sensor_type_a\":2")!=std::string::npos);
    assert(server.body.find("\"protection_enabled\":0")!=std::string::npos);
    assert(server.body.find("\"device_name\":\"Gaming PC\"")!=std::string::npos);
    assert(server.body.find("\"status_colours\":[")!=std::string::npos);
    assert(server.body.find("wifi-pass-123")==std::string::npos);
    assert(server.body.find("secret-password-123")==std::string::npos);
    assert(server.responseHeaders["Content-Disposition"].find(".json")!=std::string::npos);
    reset();loggedIn=false;expectError(0);
    reset();headersOk=false;expectError(403);
    reset();server.confirm="NO";expectError(403);
    reset();server.fields.pop_back();expectError(400);
    reset();server.fields[5].first="power";expectError(400);
    reset();server.fields[5].second="255";expectError(400);
    reset();server.fields[3].second="3";expectError(400);
    reset();server.fields[2].second="";expectError(400);
    reset();server.fields[15].second="15";expectError(400);
    for(unsigned i=0;i<5;++i){reset();if(i==0)otaBusy=true;if(i==1)relayActive=true;
        if(i==2)matterCommandPending=true;
        if(i==3)restartAt=2;
        if(i==4)cooldown=4;
        importConfigBackup();assert(server.code==409 && blobs.empty());
    }
    reset();failNamespace="ipmi-colours";importConfigBackup();assert(server.code==500 && !otaBusy && !restartAt);
    assert(blobs["ipmi-pins"].size()==sizeof(pinConfig));
    reset();server.fields[13].second="20";server.fields[20].second="13";
    importConfigBackup();
    assert(server.code==200 && restartAt==1042 && otaBusy && relayStops==1 && logs==1);
    ipmi::NamedNetworkSettings written;
    memcpy(&written,blobs["ipmi-network"].data(),sizeof(written));
    assert(!strcmp(written.deviceName,"Streamer PC"));
    assert(!strcmp(written.network.wifiPassword,"wifi-pass-123"));
    assert(!strcmp(written.network.webPassword,"secret-password-123"));
    assert(blobs["ipmi-pins"].size()==sizeof(ipmi::PinSettings));
    assert(blobs["ipmi-colours"].size()==sizeof(ipmi::StatusColours));
    // Version 2 backups are still importable; new ordinary case output stays unwired.
    reset();server.fields[1].second="2";server.fields.erase(server.fields.begin()+12);
    importConfigBackup();assert(server.code==200);
    ipmi::PinSettings older;
    memcpy(&older,blobs["ipmi-pins"].data(),sizeof(older));
    assert(older.casePled==0);

    // Version 4 exports/restores the complete thermal configuration as well.
    reset();thermalConfig.sensorTypeA=1;thermalConfig.sensorTypeB=0;
    sendConfigBackup();assert(server.body.find("\"sensor_type_a\":1")!=std::string::npos);
    reset();server.fields[1].second="4";
    const char *thermalFields[]={"gpio_a","gpio_b","sensor_type_a","sensor_type_b","warning_c","critical_c","rise_tenths","auto_shutdown"};
    const unsigned values[]={1,2,1,0,55,70,20,0};
    for(unsigned i=0;i<8;++i)server.fields.push_back({thermalFields[i],String(values[i])});
    importConfigBackup();assert(server.code==200);
    assert(blobs["ipmi-thermal"].size()==sizeof(thermalConfig));
    ipmi::ThermalSettings updated;
    memcpy(&updated,blobs["ipmi-thermal"].data(),sizeof(updated));
    assert(updated.sensorTypeA==1&&updated.sensorTypeB==0);
    reset();server.fields[1].second="4";
    for(unsigned i=0;i<8;++i)server.fields.push_back({thermalFields[i],String(values[i])});
    server.fields.back().second="2";expectError(400); // cannot import unsupported shutdown mode
    reset();server.fields[1].second="4";
    for(unsigned i=0;i<8;++i)server.fields.push_back({thermalFields[i],String(values[i])});
    failNamespace="ipmi-thermal";importConfigBackup();
    assert(server.code==500 && !restartAt && !otaBusy);
    // Importing an armed backup may not enable shutdown on an untested controller.
    reset();server.fields[1].second="4";
    for(unsigned i=0;i<8;++i)server.fields.push_back({thermalFields[i],String(values[i])});
    server.fields.back().second="1";expectError(423);
    // v5 preserves Disabled on either channel and the master switch, without a larger NVS record.
    reset();server.fields[1].second="5";
    const char *v5Fields[]={"gpio_a","gpio_b","sensor_type_a","sensor_type_b","warning_c","critical_c","rise_tenths","auto_shutdown","protection_enabled"};
    const unsigned v5Values[]={1,2,1,2,55,70,20,0,1};
    for(unsigned i=0;i<9;++i)server.fields.push_back({v5Fields[i],String(v5Values[i])});
    importConfigBackup();assert(server.code==200);
    memcpy(&updated,blobs["ipmi-thermal"].data(),sizeof(updated));
    assert(ipmi::thermalProtectionEnabled(updated)&&updated.sensorTypeA==1&&updated.sensorTypeB==ipmi::THERMISTOR_DISABLED);
    reset();server.fields[1].second="5";
    for(unsigned i=0;i<9;++i)server.fields.push_back({v5Fields[i],String(v5Values[i])});
    server.fields.back().second="0";
    importConfigBackup();assert(server.code==200);
    memcpy(&updated,blobs["ipmi-thermal"].data(),sizeof(updated));
    assert(!ipmi::thermalProtectionEnabled(updated));
    reset();server.fields[1].second="5";
    for(unsigned i=0;i<9;++i)server.fields.push_back({v5Fields[i],String(v5Values[i])});
    server.fields.back().second="2";expectError(400);
    // Version 3 still imports without overwriting existing thermal configuration.
    reset();thermalConfig.sensorTypeB=1;importConfigBackup();assert(server.code==200);
    assert(!blobs.count("ipmi-thermal"));
    reset();server.fields[1].second="6";server.fields.push_back({"case_power_in","12"});
    for(unsigned i=0;i<9;++i)server.fields.push_back({v5Fields[i],String(v5Values[i])});
    importConfigBackup();assert(server.code==200&&clearFeedbackOnRestart);
    memcpy(&older,blobs["ipmi-pins"].data(),sizeof(older));assert(older.casePower==12);
    reset();server.fields[1].second="6";server.fields.push_back({"case_power_in","9"});
    for(unsigned i=0;i<9;++i)server.fields.push_back({v5Fields[i],String(v5Values[i])});
    expectError(400);
    puts("PASS: backup v5 master/disabled sensors, v4 sensor curves, v2/v3 compatibility, validation, rollback and credentials");
}

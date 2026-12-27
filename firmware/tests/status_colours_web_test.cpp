#include <cassert>
#include <cstring>
#include <string>
#include <vector>
#include <cstdio>
#include "../MiniIPMIMatter/PinSettings.h"
#include "../MiniIPMIMatter/StatusColours.h"
struct String:std::string{using std::string::string;using std::string::operator=;String(std::string s):std::string(s){}String(unsigned v):std::string(std::to_string(v)){}const char *c_str()const{return std::string::c_str();}};
#define portENTER_CRITICAL(x) ((void)(x))
#define portEXIT_CRITICAL(x) ((void)(x))
int commandMux=0;
ipmi::StatusColours colourConfig;
bool loggedIn=true,headers=true,storageOpen=true,storageWrite=true,otaBusy=false,relayActive=false,matterCommandPending=false;
unsigned writes=0,published=0,pixels=0,events=0,cooldown=0;
uint32_t restartAt=0;
uint32_t millis(){return 300;}
unsigned lockoutRemaining(uint32_t){return cooldown;}
bool authorised(){return loggedIn;}
bool mutationHeaderOk(){return headers;}
void logEvent(const char*){++events;}
void pollFeedback(uint32_t){++pixels;}
void pollMatterPublish(bool force){assert(force);++published;}
String jsonText(const char *s){return String("\"")+s+"\"";}
struct Server{
    std::vector<std::pair<String,String>> fields;
    String confirm="YES",body;
    int code=0;
    int args(){return int(fields.size());}
    String argName(int i){return fields.at(i).first;}
    String arg(const char* n){for(auto &f:fields)if(f.first==n)return f.second;return "";}
    String header(const char*){return confirm;}
    void send(int c,const char*,String b){code=c;body=b;}
}server;
void apiError(int code,const char *text){server.code=code;server.body=text;}
std::vector<uint8_t> savedBlob;
struct Preferences{
    bool begin(const char *name,bool){assert(!strcmp(name,"ipmi-colours"));return storageOpen;}
    size_t getBytesLength(const char *){return savedBlob.size();}
    size_t getBytes(const char *,void *data,size_t size){if(savedBlob.size()!=size)return 0;memcpy(data,savedBlob.data(),size);return size;}
    size_t putBytes(const char *,const void *bytes,size_t size){++writes;if(!storageWrite)return 0;const uint8_t *p=(const uint8_t*)bytes;savedBlob.assign(p,p+size);return size;}
    void end(){}
};
#include "../MiniIPMIMatter/ColoursWeb.h"
void reset(){colourConfig=ipmi::StatusColours{};loggedIn=headers=storageOpen=storageWrite=true;otaBusy=relayActive=matterCommandPending=false;restartAt=cooldown=0;writes=published=pixels=events=0;savedBlob.clear();server=Server{};for(unsigned i=0;i<ipmi::STATUS_COUNT;++i)server.fields.push_back({String("state_")+String(i),String(unsigned(colourConfig.choices[i]))});}
int main(){
    reset();sendColours();assert(server.code==200&&server.body.find("\"name\":\"Fresh PC telemetry\"")!=std::string::npos&&server.body.find("\"name\":\"Pink\"")!=std::string::npos);
    reset();loggedIn=false;saveColours();assert(writes==0);sendColours();assert(server.code==0);
    reset();headers=false;saveColours();assert(server.code==403&&writes==0);
    reset();server.confirm="NO";saveColours();assert(server.code==403&&writes==0);
    reset();server.fields.pop_back();saveColours();assert(server.code==400&&writes==0);
    reset();server.fields[1].first="state_0";saveColours();assert(server.code==400&&writes==0);
    reset();server.fields[5].second="256";saveColours();assert(server.code==400&&writes==0);
    reset();server.fields[5].second="15";saveColours();assert(server.code==400&&writes==0);
    reset();server.fields[5].second="1x";saveColours();assert(server.code==400&&writes==0);
    for(unsigned i=0;i<5;++i){reset();if(i==0)otaBusy=true;if(i==1)relayActive=true;if(i==2)matterCommandPending=true;if(i==3)restartAt=1;if(i==4)cooldown=2;saveColours();assert(server.code==409&&writes==0&&published==0);}
    reset();storageOpen=false;saveColours();assert(server.code==500&&writes==0&&published==0&&pixels==0);
    reset();storageWrite=false;saveColours();assert(server.code==500&&writes==1&&published==0&&pixels==0);
    reset();server.fields[5].second="13";server.fields[6].second="5";saveColours();assert(server.code==200&&writes==1&&published==1&&pixels==1&&events==1&&!restartAt&&colourConfig.choices[5]==13);
    ipmi::StatusColours check;assert(ipmi::decodeStatusColours(savedBlob.data(),savedBlob.size(),check)&&check.choices[5]==13);
    colourConfig=ipmi::StatusColours{};loadStatusColours();assert(colourConfig.choices[5]==13);
    savedBlob[6]=255;colourConfig=ipmi::StatusColours{};loadStatusColours();assert(colourConfig.choices[5]==5); // malformed record cannot change defaults
    puts("PASS: separate colour endpoint authentication, strict nine-field POST, blocked states, persistence, live application, and corruption fallback");
}

#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <string>
#include <vector>
#include <map>
#include "nvs.h"
struct Namespace {std::string name;unsigned keys;size_t entries;bool error=false;};
std::vector<Namespace> spaces={
    {"ipmi-history",8,88},{"chip-kvs",6,250},{"ipmi-network",2,19},{"other",1,120},{"empty",0,0}
};
bool statFail=false,iterFail=false,loggedIn=true;
struct FakeNvsIterator{unsigned space=0,key=0;};
unsigned handles=0,iterators=0;
esp_err_t nvs_get_stats(const char* part,nvs_stats_t* s) {
    if(!strcmp(part,"ipmi_hist"))return ESP_ERR_NVS_NOT_FOUND;
    assert(!strcmp(part,"nvs"));if(statFail)return 1;
    s->used_entries=482;s->free_entries=148;s->available_entries=22;s->total_entries=630;s->namespace_count=5;return ESP_OK;
}
esp_err_t nvs_entry_find(const char* part,const char* ns,nvs_type_t type,nvs_iterator_t* it) {
    assert(!strcmp(part,"nvs")&&!ns&&type==NVS_TYPE_ANY);
    *it=new FakeNvsIterator; ++iterators;
    while((*it)->space<spaces.size()&&!spaces[(*it)->space].keys)++(*it)->space;
    if((*it)->space==spaces.size())return ESP_ERR_NVS_NOT_FOUND;
    return ESP_OK;
}
esp_err_t nvs_entry_info(nvs_iterator_t it,nvs_entry_info_t* info) {
    if(iterFail)return 1;
    const auto& ns=spaces.at(it->space);
    snprintf(info->namespace_name,sizeof(info->namespace_name),"%s",ns.name.c_str());
    strcpy(info->key,"SECRET_KEY");return ESP_OK;
}
esp_err_t nvs_entry_next(nvs_iterator_t* it) {
    auto& cur=**it;
    if(++cur.key>=spaces.at(cur.space).keys) {
        cur.key=0;do{++cur.space;}while(cur.space<spaces.size()&&!spaces[cur.space].keys);
    }
    if(cur.space>=spaces.size()){delete *it;*it=nullptr;--iterators;return ESP_ERR_NVS_NOT_FOUND;}
    return ESP_OK;
}
void nvs_release_iterator(nvs_iterator_t it){if(it){delete it;--iterators;}}
esp_err_t nvs_open(const char* name,nvs_open_mode_t mode,nvs_handle_t* h) {
    assert(mode==NVS_READONLY);
    for(unsigned i=0;i<spaces.size();++i)if(spaces[i].name==name){*h=i;++handles;return ESP_OK;}
    return ESP_ERR_NVS_NOT_FOUND;
}
void nvs_close(nvs_handle_t){assert(handles>0);--handles;}
esp_err_t nvs_get_used_entry_count(nvs_handle_t h,size_t* used) {
    if(spaces.at(h).error)return 1;
    *used=spaces.at(h).entries;return ESP_OK;
}
const char* esp_err_to_name(esp_err_t){return "test error";}
struct SerialStub {
    std::string out;
    template<class... Args>void printf(const char* fmt,Args... args){char buf[256];snprintf(buf,sizeof(buf),fmt,args...);out+=buf;}
}Serial;
struct String:std::string {
    using std::string::string;using std::string::operator=;String(std::string s):std::string(s){}
    String(unsigned v):std::string(std::to_string(v)){}
};
bool authorised(){return loggedIn;}
String jsonText(const char* text){return String("\"")+text+"\"";}
struct Server{int code=0;String body;void send(int c,const char*,const String& b){code=c;body=b;}}server;
void apiError(int c,const char* msg){server.code=c;server.body=msg;}
#include "../MiniIPMIMatter/NvsDiagnostics.h"
#include "../MiniIPMIMatter/NvsUsageWeb.h"
int main(){
    ipmi::NvsUsage usage{};
    ipmi::collectNvsUsage(usage);
    assert(!usage.partial&&!usage.error&&usage.count==4&&!handles&&!iterators);
    assert(ipmi::nvsReserved(usage.stats)==126);
    assert(!strcmp(usage.rows[0].name,"chip-kvs")&&usage.rows[0].entries==251);
    assert(usage.accounted==481); // Empty namespace is accounted in total, not iterator.
    printNvsDiagnostic();
    assert(Serial.out.find("available=22 reserved=126")!=std::string::npos);
    assert(Serial.out.find("chip-kvs entries=251 keys=6")!=std::string::npos);
    assert(Serial.out.find("SECRET_KEY")==std::string::npos);
    loggedIn=false;sendNvsUsage();assert(server.code==0);loggedIn=true;
    sendNvsUsage();assert(server.code==200&&server.body.find("\"available\":22")!=std::string::npos);
    assert(server.body.find("\"other\":1")!=std::string::npos&&server.body.find("SECRET_KEY")==std::string::npos);
    // History still appears with its single namespace overhead when emptied.
    spaces[0].keys=0;spaces[0].entries=0;usage={};ipmi::collectNvsUsage(usage);
    assert(usage.count==4&&!strcmp(usage.rows[3].name,"ipmi-history")&&usage.rows[3].entries==1);
    spaces[1].error=true;usage={};ipmi::collectNvsUsage(usage);assert(usage.partial&&!handles&&!iterators);
    spaces[1].error=false;iterFail=true;usage={};ipmi::collectNvsUsage(usage);assert(usage.partial&&!handles&&!iterators);
    iterFail=false;statFail=true;sendNvsUsage();assert(server.code==500&&!handles&&!iterators);
    puts("PASS: read-only namespace entry counts, available/reserved space, sorted totals, empty namespace, errors, no key/value disclosure and authenticated API");
}

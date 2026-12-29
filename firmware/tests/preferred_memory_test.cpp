#include <cassert>
#include <cstdlib>
#include <cstdio>
#include <string>
#include <vector>
#define ARDUINO_ARCH_ESP32 1
#include "../MiniIPMIMatter/PreferredMemory.h"
#include "../MiniIPMIMatter/PowerHistory.h"
bool psramPresent=true,psramAlloc=true,internalAlloc=true;
unsigned psAttempts=0,intAttempts=0,frees=0;
size_t heap_caps_get_total_size(uint32_t caps){
    assert(caps==MALLOC_CAP_SPIRAM);return psramPresent?2097152:0;
}
void *heap_caps_malloc(size_t n,uint32_t caps) {
    if(caps==(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT)){++psAttempts;return psramAlloc?std::malloc(n):nullptr;}
    assert(caps==(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));++intAttempts;
    return internalAlloc?std::malloc(n):nullptr;
}
void heap_caps_free(void *ptr){++frees;std::free(ptr);}

using String=std::string;
constexpr int CONTENT_LENGTH_UNKNOWN=-1;
struct Http {
    int code=0,length=0;unsigned terminators=0;
    std::string data;std::vector<size_t> chunks;
    void setContentLength(int len){length=len;}
    void send(int status,const char *type,const char *body){
        assert(std::string(type)=="application/json" && !*body);code=status;
    }
    void sendContent(const char *part,size_t n){
        if(!n){++terminators;return;}
        chunks.push_back(n);data.append(part,n);
    }
};
#include "../MiniIPMIMatter/JsonChunks.h"
int main(){
    using namespace ipmi;
    {
        PreferredObject<PowerHistory> cached;
        assert(cached.bytes()==0 && cached.location()==RamLocation::Unavailable);
        auto *h=cached.ensure();
        assert(h && cached.ensure()==h && cached.location()==RamLocation::Psram && psAttempts==1 && !intAttempts);
        assert(cached.bytes()==sizeof(PowerHistory) && sizeof(cached)<64);
        h->startBoot();
        for(unsigned n=0;n<80;++n){auto r=h->next(HistoryKind::Power,0,n,0,"Web");assert(h->accept(r));}
        unsigned records=0;
        assert(h->visit([&](const HistoryRecord&r,unsigned index){assert(r.sequence==17+index);++records;})==64 && records==64);
        cached.reset();assert(!cached.get() && cached.bytes()==0 && frees==1);
        // Absent PSRAM must not even attempt external allocation.
        psramPresent=false;
        assert(cached.ensure() && cached.location()==RamLocation::Internal && psAttempts==1 && intAttempts==1);
        cached.reset();
        // Present but exhausted PSRAM must fall back to internal.
        psramPresent=true;psramAlloc=false;
        assert(cached.ensure() && cached.location()==RamLocation::Internal && psAttempts==2 && intAttempts==2);
        cached.reset();
        internalAlloc=false;
        assert(!cached.ensure() && cached.location()==RamLocation::Unavailable && cached.bytes()==0);
    }
    for(int mode=0;mode<3;++mode) {
        psramPresent=mode==0;psramAlloc=true;internalAlloc=mode<2;
        Http http;
        {
            JsonChunks<Http> json(http);
            std::string expected="[";
            json.append("[");json.append("");
            for(int i=0;i<64;++i){
                String row=(i?",":"")+String("\"")+std::string(150,'A'+i%15)+"\"";
                json.append(row);expected+=row;
            }
            json.append("]");expected+="]";json.finish();
            assert(http.data==expected && http.code==200 && http.length==CONTENT_LENGTH_UNKNOWN && http.terminators==1);
            for(auto n:http.chunks)assert(n<=1024);
            assert(mode==2?http.chunks.size()==66:http.chunks.size()<20);
        }
    }
    puts("PASS: PSRAM allocation, no-PSRAM fallback, exhausted PSRAM/internal failure, chronological history and bounded JSON in all memory modes");
}

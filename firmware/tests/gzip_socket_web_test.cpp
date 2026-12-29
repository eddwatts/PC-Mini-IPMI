#include <cassert>
#include <cerrno>
#include <vector>
#include <string>
#include "GzipSocketWeb.h"
uint32_t fakeMillis=0;
FakeSerial Serial;
FakeEsp ESP;
bool stopped=false, retry=false, headSent=false;
unsigned socketCalls=0;
std::vector<uint8_t> received;
int lwip_send(int fd,const void* data,size_t length,int flags){
    assert(fd==12 && flags==MSG_DONTWAIT && headSent && length<=ipmi::GZIP_WRITE_BYTES);
    ++socketCalls;
    if(retry){errno=ENOBUFS;return -1;}
    auto p=static_cast<const uint8_t*>(data);
    received.insert(received.end(),p,p+length);
    return int(length);
}
struct Client {
    int fd(){return stopped?-1:12;}
    void stop(){stopped=true;}
};
struct Server {
    size_t size=0;
    void sendHeader(const char* key,const char* value){assert(std::string(key)=="Content-Encoding" && std::string(value)=="gzip");}
    void setContentLength(size_t n){size=n;}
    void send(int code,const char* mime,const char* body){
        assert(code==200 && std::string(mime)=="text/html; charset=utf-8" && !*body);
        headSent=true;
    }
    Client client(){return {};}
};
int main(){
    Server server;
    std::vector<uint8_t> bytes(14739);
    for(size_t i=0;i<bytes.size();++i)bytes[i]=uint8_t(i);
    sendGzipHtml(server,bytes.data(),bytes.size());
    assert(received==bytes && !stopped && server.size==bytes.size() && socketCalls>1);
    retry=true;received.clear();fakeMillis=0;socketCalls=0;headSent=false;
    sendGzipHtml(server,bytes.data(),bytes.size());
    assert(stopped && received.empty() && fakeMillis==ipmi::GZIP_WRITE_DEADLINE_MS && socketCalls>1);
    puts("PASS: actual socket wrapper sends bytes using nonblocking flags, handles ENOBUFS and stops stalled connection");
}

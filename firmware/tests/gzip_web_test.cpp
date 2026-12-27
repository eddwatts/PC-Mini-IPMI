#include <cassert>
#include <cstring>
#include <iostream>
#include <string>
#include "GzipWeb.h"

struct FakeWebServer {
    std::string headerName,headerValue,contentType;
    int status=0;
    size_t length=0;
    const char *payload=nullptr;
    bool headerSent=false;
    void sendHeader(const char* key,const char* value) {
        assert(!headerSent);headerName=key;headerValue=value;headerSent=true;
    }
    void send_P(int code,const char *mime,const char* bytes,size_t size) {
        assert(headerSent);
        status=code;contentType=mime;payload=bytes;length=size;
    }
};

int main() {
    const uint8_t compressed[]={0x1f,0x8b,0x08,0x00,0x00,0x00};
    FakeWebServer s;
    sendGzipHtml(s,compressed,sizeof(compressed));
    assert(s.status==200);
    assert(s.headerName=="Content-Encoding" && s.headerValue=="gzip");
    assert(s.contentType=="text/html; charset=utf-8");
    assert(s.length==sizeof(compressed));
    assert(s.payload==reinterpret_cast<const char*>(compressed));
    // A NUL within gzip bytes must not truncate the transmitted resource.
    assert(std::strlen(s.payload)<s.length);
    std::cout<<"PASS: gzip header, 200 HTML MIME and explicit binary byte length\n";
}

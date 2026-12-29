#include <algorithm>
#include <cassert>
#include <cerrno>
#include <iostream>
#include <string>
#include <vector>
#include "GzipWeb.h"

struct FakeWebServer {
    std::string headerName,headerValue,contentType;
    int status=0;
    size_t length=0;
    bool headerSent=false;
    void sendHeader(const char* key,const char* value) {
        assert(!headerSent);headerName=key;headerValue=value;
    }
    void setContentLength(size_t size) {
        assert(!headerSent);length=size;
    }
    void send(int code,const char *mime,const char* body) {
        assert(!headerSent && *body=='\0' && headerValue=="gzip");
        status=code;contentType=mime;headerSent=true;
    }
};
struct FakeTransport {
    FakeWebServer& server;
    std::vector<uint8_t> received;
    uint32_t time=0;
    size_t maxAccept=ipmi::GZIP_WRITE_BYTES;
    unsigned calls=0, retryFirst=0;
    bool alwaysRetry=false, fail=false, aborted=false, returnZero=false;
    ipmi::GzipWriteAttempt write(const uint8_t* bytes,size_t size) {
        assert(server.headerSent && size && size<=ipmi::GZIP_WRITE_BYTES);
        ++calls;
        if(alwaysRetry || calls<=retryFirst)return {0,ENOMEM,true};
        if(fail)return {0,EPIPE,false};
        if(returnZero)return {0,0,false};
        const auto n=std::min(size,maxAccept);
        received.insert(received.end(),bytes,bytes+n);
        return {n,0,false};
    }
    uint32_t now()const{return time;}
    void pause(uint32_t ms){assert(ms>=1);time+=ms;}
    void abort(){aborted=true;}
};

int main() {
    // More than one chunk, with embedded zero bytes and non-aligned final chunk.
    std::vector<uint8_t> compressed(9984);
    for(size_t i=0;i<compressed.size();++i)compressed[i]=uint8_t(i);
    {
        FakeWebServer server;
        FakeTransport tx{server,{}};
        const auto r=ipmi::sendGzipHtml(server,compressed.data(),compressed.size(),tx);
        assert(server.status==200 && server.headerSent);
        assert(server.headerName=="Content-Encoding" && server.headerValue=="gzip");
        assert(server.contentType=="text/html; charset=utf-8" && server.length==compressed.size());
        assert(r.sent==compressed.size() && !r.timedOut && !tx.aborted);
        assert(tx.received==compressed && tx.calls>1 && tx.time>0);
    }
    {
        FakeWebServer server;
        FakeTransport tx{server,{}};
        tx.maxAccept=87;tx.retryFirst=3;
        const auto r=ipmi::sendGzipHtml(server,compressed.data(),compressed.size(),tx);
        assert(r.sent==compressed.size() && r.retries==3 && !r.timedOut && !tx.aborted);
        assert(tx.received==compressed); // no bytes dropped or duplicated after partial writes
    }
    {
        FakeWebServer server;
        FakeTransport tx{server,{}};
        tx.alwaysRetry=true;
        tx.time=UINT32_MAX-100; // deadline also works over millis() rollover
        const uint32_t start=tx.time;
        const auto r=ipmi::sendGzipHtml(server,compressed.data(),compressed.size(),tx);
        assert(r.sent==0 && r.timedOut && tx.aborted && r.retries>0 && r.error==ENOMEM);
        assert(uint32_t(tx.time-start)==ipmi::GZIP_WRITE_DEADLINE_MS);
    }
    {
        FakeWebServer server;
        FakeTransport tx{server,{}};
        tx.fail=true;
        const auto r=ipmi::sendGzipHtml(server,compressed.data(),compressed.size(),tx);
        assert(r.sent==0 && !r.timedOut && tx.aborted && r.error==EPIPE && tx.calls==1);
    }
    {
        FakeWebServer server;
        FakeTransport tx{server,{}};
        tx.returnZero=true;
        const auto r=ipmi::sendGzipHtml(server,compressed.data(),compressed.size(),tx);
        assert(r.sent==0 && !r.timedOut && tx.aborted && tx.calls==1);
    }
    std::cout<<"PASS: gzip headers, binary payload, paced chunks, partial writes, transient errors, rollover-safe deadline and aborted failures\n";
}

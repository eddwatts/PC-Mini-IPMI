#pragma once
#include <string.h>
#include "PreferredMemory.h"
// Arduino's synchronous WebServer handles one request on the controller loop.
// Stage at most a small batch in PSRAM, with internal-RAM fallback. The
// socket API copies task-context bytes; this is not a DMA or flash-I/O buffer.
// If even the staging allocation fails, send the individual bounded records
// directly. Caller retains the normal authentication and action guards.
template<class HttpServer,class Allocator=ipmi::TaskRamAllocator>
class JsonChunks {
    struct Buffer {char data[1024];};
    HttpServer &http;
    ipmi::PreferredObject<Buffer,Allocator> buffer;
    Buffer *pending=nullptr;
    size_t used=0;
public:
    explicit JsonChunks(HttpServer &server):http(server){
        pending=buffer.ensure();
        http.setContentLength(CONTENT_LENGTH_UNKNOWN);
        http.send(200,"application/json","");
    }
    void flush(){
        if(pending && used){http.sendContent(pending->data,used);used=0;}
    }
    void append(const String &part){
        const size_t n=part.length();
        if(!n)return; // A zero-length HTTP chunk would terminate the response.
        if(!pending || n>sizeof(pending->data)){
            flush();http.sendContent(part.c_str(),n);return;
        }
        if(used+n>sizeof(pending->data))flush();
        memcpy(pending->data+used,part.c_str(),n);used+=n;
    }
    void finish(){flush();http.sendContent("",0);}
};

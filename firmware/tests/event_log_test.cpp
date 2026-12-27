#include <cassert>
#include <cstdio>
#include <string>
#include "../MiniIPMIMatter/EventLog.h"
int main(){
 ipmi::EventLog log;ipmi::Event out[32];assert(log.snapshot(out)==0);
 for(unsigned i=0;i<50;++i){auto text="request "+std::to_string(i);log.append(i,text.c_str());}
 assert(log.snapshot(out)==32);
 for(unsigned i=0;i<32;++i){assert(out[i].seconds==i+18);assert(std::string(out[i].text)=="request "+std::to_string(i+18));}
 const auto saved=std::string(out[31].text);log.append(51,std::string(500,'X').c_str());assert(std::string(out[31].text)==saved);
 assert(log.snapshot(out)==32&&out[31].seconds==51);assert(strlen(out[31].text)==99&&out[31].text[99]==0);
 log.append(52,"short");log.snapshot(out);assert(std::string(out[31].text)=="short");
 puts("PASS: 32-entry rolling log, chronological snapshots, oldest eviction, truncation, terminators and stable copied snapshots");
}

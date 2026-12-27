#include <cassert>
#include <cstring>
#include <cstdio>
#include "../MiniIPMIMatter/PowerHistory.h"
int main(){
    ipmi::PowerHistory history;
    assert(history.bootNumber()==1 && history.nextSequence()==1);
    history.startBoot();
    ipmi::HistoryRecord boot=history.next(ipmi::HistoryKind::Boot,0,0,0,"Controller started");
    assert(boot.sequence==1 && boot.boot==1 && boot.utc==0);
    assert(history.accept(boot));
    assert(!history.accept(boot));
    ipmi::HistoryRecord off=history.next(ipmi::HistoryKind::PcOff,1780000000,123456,3600,"PC off");
    assert(history.accept(off));
    assert(off.pc_session_s==3600);
    ipmi::HistoryRecord entries[ipmi::HISTORY_SLOTS];
    assert(history.snapshot(entries)==2 && entries[0].sequence==1 && entries[1].sequence==2);
    ipmi::PowerHistory recovered;
    recovered.restore(boot.sequence%ipmi::HISTORY_SLOTS,boot);
    recovered.restore(off.sequence%ipmi::HISTORY_SLOTS,off);
    assert(recovered.nextSequence()==3 && recovered.bootNumber()==2);
    recovered.startBoot();
    for(unsigned i=0;i<75;++i){
        auto r=recovered.next(ipmi::HistoryKind::Power,1780000000+i,i,0,"Web");
        assert(recovered.accept(r));
    }
    assert(recovered.snapshot(entries)==64);
    assert(entries[0].sequence==14 && entries[63].sequence==77);
    ipmi::PowerHistory flashReload;
    for(const auto &entry:entries){flashReload.restore(entry.sequence%64,entry);}
    assert(flashReload.snapshot(entries)==64 && flashReload.nextSequence()==78 && flashReload.bootNumber()==3);
    ipmi::HistoryRecord corrupt=entries[0];corrupt.magic=0;
    flashReload.restore(corrupt.sequence%64,corrupt);
    assert(flashReload.snapshot(entries)==64);
    corrupt=entries[0];memset(corrupt.detail,'A',sizeof(corrupt.detail));
    assert(!ipmi::validHistoryRecord(corrupt,corrupt.sequence%64));
    char key[5];ipmi::historyKey(63,key);assert(strcmp(key,"e63")==0);
    assert(strcmp(ipmi::historyKindName(ipmi::HistoryKind::ForceOff),"FORCE_OFF_BUTTON")==0);
    puts("PASS: persistent 64-entry rolling history, restart restoration, session durations, sequencing and corrupt records");
}

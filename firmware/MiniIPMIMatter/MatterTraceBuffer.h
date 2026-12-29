#pragma once
#include <stddef.h>
#include <stdint.h>

// No dynamic allocation. Caller serialises access across CHIP/IDF/loop tasks.
// Whole entries are dropped on overflow, rather than blocking producers.
namespace ipmi {
template<size_t Capacity> class MatterTraceBuffer {
    char bytes[Capacity]{};
    size_t head=0,used=0;
    uint32_t dropped=0;
public:
    bool push(const char* line,size_t len,size_t reserve=0) {
        if(reserve>Capacity-used || len>Capacity-used-reserve){++dropped;return false;}
        for(size_t i=0;i<len;++i)bytes[(head+used+i)%Capacity]=line[i];
        used+=len;return true;
    }
    size_t peek(char* dest,size_t max)const {
        const size_t count=used<max?used:max;
        for(size_t i=0;i<count;++i)dest[i]=bytes[(head+i)%Capacity];
        return count;
    }
    void consume(size_t count) {
        if(count>used)count=used;
        head=(head+count)%Capacity;used-=count;
    }
    bool pending()const{return used || dropped;}
    uint32_t takeDropped(){const auto count=dropped;dropped=0;return count;}
};
}

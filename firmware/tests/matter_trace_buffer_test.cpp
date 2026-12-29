#include <cassert>
#include <cstdio>
#include <cstring>
#include "MatterTraceBuffer.h"
int main() {
    ipmi::MatterTraceBuffer<8> buffer;
    char out[9]{};
    assert(!buffer.pending());
    assert(buffer.push("abcdef",6));
    assert(!buffer.push("xyz",3)); // overflow drops whole entry
    assert(buffer.takeDropped()==1);
    assert(buffer.peek(out,3)==3 && !memcmp(out,"abc",3));
    buffer.consume(2); // partial serial write
    assert(buffer.push("XYZ",3)); // wraps
    assert(buffer.peek(out,8)==7 && !memcmp(out,"cdefXYZ",7));
    buffer.consume(7);assert(!buffer.pending());
    assert(buffer.push("12345678",8));
    assert(buffer.peek(out,8)==8 && !memcmp(out,"12345678",8));
    buffer.consume(8);assert(!buffer.pending());
    assert(!buffer.push("123456",6,3));
    assert(buffer.takeDropped()==1);
    assert(buffer.push("12345",5,3));
    assert(buffer.push("abc",3));
    assert(buffer.peek(out,8)==8 && !memcmp(out,"12345abc",8));buffer.consume(8);
    puts("PASS: bounded Matter trace buffer, wrap, whole-entry overflow and partial writes");
}

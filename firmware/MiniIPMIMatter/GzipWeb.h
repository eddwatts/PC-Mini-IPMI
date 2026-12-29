#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace ipmi {
// Keep the page in flash. Offer small RAM-backed writes to the TCP stack,
// allowing its transmit buffers to drain between writes. Binary NULs are valid.
constexpr size_t GZIP_WRITE_BYTES = 512;
constexpr uint32_t GZIP_WRITE_DEADLINE_MS = 2000;
constexpr uint32_t GZIP_WRITE_PACE_MS = 4;

struct GzipWriteAttempt {
    size_t bytes;
    int error;
    bool retryable;
};
struct GzipTransfer {
    size_t sent = 0;
    unsigned retries = 0;
    int error = 0;
    bool timedOut = false;
};

// Transport supplies write(), now(), pause(), abort(). It must not block on
// socket writes. Keep this independent of Arduino for deterministic host tests.
template<typename Transport>
GzipTransfer writeGzipBody(Transport& transport, const uint8_t* bytes, size_t length) {
    GzipTransfer result;
    uint8_t buffer[GZIP_WRITE_BYTES];
    const uint32_t start = transport.now();
    while(result.sent < length) {
        if(uint32_t(transport.now() - start) >= GZIP_WRITE_DEADLINE_MS) {
            result.timedOut = true;
            break;
        }
        const size_t remaining = length - result.sent;
        const size_t count = remaining < sizeof(buffer) ? remaining : sizeof(buffer);
        // ESP32 PROGMEM is memory-mapped; memcpy reads only the current chunk.
        memcpy(buffer, bytes + result.sent, count);
        const GzipWriteAttempt attempt = transport.write(buffer, count);
        if(attempt.bytes && attempt.bytes <= count) {
            result.sent += attempt.bytes;
        } else if(attempt.retryable && !attempt.bytes) {
            ++result.retries;
            result.error = attempt.error;
        } else {
            result.error = attempt.error;
            break;
        }
        if(result.sent < length) transport.pause(GZIP_WRITE_PACE_MS);
    }
    // Never leave an intentionally truncated Content-Length response open.
    if(result.sent != length) transport.abort();
    return result;
}

template<typename HttpServer, typename Transport>
GzipTransfer sendGzipHtml(HttpServer& http, const uint8_t* bytes, size_t length, Transport& transport) {
    // send() with an explicit content length and empty body emits just headers.
    // Security headers and access checks are still supplied by the callers.
    http.sendHeader("Content-Encoding", "gzip");
    http.setContentLength(length);
    http.send(200, "text/html; charset=utf-8", "");
    return writeGzipBody(transport, bytes, length);
}
}

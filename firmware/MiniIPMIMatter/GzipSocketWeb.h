#pragma once
#include <Arduino.h>
#include <errno.h>
#include <lwip/sockets.h>
#include "GzipWeb.h"

// Use the accepted WebServer TCP connection, not another server or socket.
// A raw nonblocking send avoids long retry loops in NetworkClient::write(),
// and lets us count partial writes and retry transient TCP buffer pressure.
template<typename Client>
struct GzipSocketTransport {
    Client& client;
    uint32_t now() const { return millis(); }
    void pause(uint32_t ms) const { delay(ms); }
    void abort() { client.stop(); }
    ipmi::GzipWriteAttempt write(const uint8_t* buffer, size_t length) {
        const int fd = client.fd();
        if(fd < 0) return {0, EBADF, false};
        const int sent = lwip_send(fd, buffer, length, MSG_DONTWAIT);
        if(sent > 0) return {size_t(sent), 0, false};
        if(sent == 0) return {0, 0, false};
        const int error = errno;
        const bool retry = error == EAGAIN || error == EWOULDBLOCK ||
                           error == ENOMEM || error == ENOBUFS || error == EINTR;
        return {0, error, retry};
    }
};

inline void printWebHeapDiagnostic(const char* stage) {
    Serial.printf("[WEB] %s heap=%u min=%u largest=%u psram_free=%u psram_min=%u psram_largest=%u\n", stage,
        static_cast<unsigned>(ESP.getFreeHeap()),
        static_cast<unsigned>(ESP.getMinFreeHeap()),
        static_cast<unsigned>(ESP.getMaxAllocHeap()),
        static_cast<unsigned>(ESP.getFreePsram()),
        static_cast<unsigned>(ESP.getMinFreePsram()),
        static_cast<unsigned>(ESP.getMaxAllocPsram()));
}

// All three static pages use this path. Log sizes/heap only, never credentials.
template<typename HttpServer>
inline void sendGzipHtml(HttpServer& http, const uint8_t* bytes, size_t length) {
    const uint32_t start = millis();
    Serial.printf("[WEB] gzip begin bytes=%u\n", static_cast<unsigned>(length));
    printWebHeapDiagnostic("before");
    auto client = http.client();
    GzipSocketTransport<decltype(client)> transport{client};
    const auto result = ipmi::sendGzipHtml(http, bytes, length, transport);
    Serial.printf("[WEB] gzip %s sent=%u/%u retries=%u errno=%d timeout=%s ms=%u\n",
        result.sent == length ? "queued" : "aborted",
        static_cast<unsigned>(result.sent), static_cast<unsigned>(length),
        result.retries, result.error, result.timedOut ? "yes" : "no",
        static_cast<unsigned>(uint32_t(millis() - start)));
    printWebHeapDiagnostic("after");
}

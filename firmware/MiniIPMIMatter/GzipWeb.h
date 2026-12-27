#pragma once
#include <stddef.h>
#include <stdint.h>

// Compressed static HTML needs no decompressor or heap buffer on the ESP32.
// send_P(..., length) is essential: gzip contains NUL bytes and cannot be
// sent using strlen_P or the three-argument send_P overload.
// The authentication/setup-mode guards belong to the callers, unchanged.
template<typename HttpServer>
inline void sendGzipHtml(HttpServer& http, const uint8_t* bytes, size_t length) {
    http.sendHeader("Content-Encoding", "gzip");
    http.send_P(200, "text/html; charset=utf-8", reinterpret_cast<const char*>(bytes), length);
}

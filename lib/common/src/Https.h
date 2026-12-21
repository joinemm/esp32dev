#pragma once

#include "Common.h"
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

namespace esp32common {

// NetworkClient::readBytes stops on -1, which TLS also returns between
// packets. Use Stream's timed reads so JSON can span multiple TLS records.
struct HttpsBody {
  Stream &stream;
  size_t remaining;

  size_t readBytes(char *buffer, size_t length) {
    if (length > remaining)
      length = remaining;
    const size_t count = stream.Stream::readBytes(buffer, length);
    remaining -= count;
    return count;
  }

  int read() {
    char c;
    return readBytes(&c, 1) ? static_cast<unsigned char>(c) : -1;
  }
};

// Consume JSON directly while the TLS connection is alive. HTTP/1.0 avoids
// chunk framing and allows servers to delimit the response by closing it.
template <typename Reader>
bool getHttps(const char *url, const char *root, Reader read,
              size_t maxBytes = 65536) {
  WiFiClientSecure client;
  client.setCACert(root);
  client.setHandshakeTimeout(8);
  HTTPClient http;
  http.useHTTP10(true);
  http.setConnectTimeout(5000);
  http.setTimeout(5000);
  if (!http.begin(client, url))
    return false;
  http.addHeader("Cache-Control", "no-cache");
  const int status = http.GET();
  if (status != HTTP_CODE_OK) {
    char details[128]{};
    client.lastError(details, sizeof(details));
    logMessage("HTTPS status %d: %s %s", status,
               HTTPClient::errorToString(status).c_str(), details);
    return false;
  }
  if (http.getSize() > 0 && size_t(http.getSize()) > maxBytes)
    return false;
  HttpsBody body{http.getStream(), maxBytes};
  return read(body);
}

} // namespace esp32common

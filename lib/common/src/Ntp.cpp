#include "Ntp.h"
#include "Common.h"

#include <Arduino.h>
#include <WiFi.h>
#include <atomic>
#include <ctime>
#include <esp_sntp.h>

namespace esp32common {

static std::atomic<bool> synchronizedClock{false};

bool clockReady() { return synchronizedClock.load(); }

void startNtp(const char *timeZone) {
  setenv("TZ", timeZone, 1);
  tzset();
  esp_sntp_set_time_sync_notification_cb([](timeval *) {
    logMessage("NTP synchronized");
    synchronizedClock.store(true);
  });
  WiFi.onEvent(
      [timeZone](arduino_event_id_t, arduino_event_info_t) {
        logMessage("Wi-Fi connected  |  IP %s  |  RSSI %d dBm",
                   WiFi.localIP().toString().c_str(),
                   static_cast<int>(WiFi.RSSI()));
        configTzTime(timeZone, "pool.ntp.org", "time.cloudflare.com");
      },
      ARDUINO_EVENT_WIFI_STA_GOT_IP);
  WiFi.onEvent(
      [](arduino_event_id_t, arduino_event_info_t info) {
        logMessage("Wi-Fi disconnected  |  reason %u",
                   static_cast<unsigned>(info.wifi_sta_disconnected.reason));
      },
      ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
}

} // namespace esp32common

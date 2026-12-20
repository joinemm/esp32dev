#include <Arduino.h>
#include <Common.h>
#include <ConfigPortal.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_sntp.h>
#include <time.h>

namespace {

using esp32common::ConfigPortal;

constexpr char portalSsid[] = "Aurora Lamp Setup";
constexpr char portalPassword[] = "aurora-setup";
constexpr uint8_t setupButtonPin = 0;
constexpr unsigned long debounceMs = 25;
ConfigPortal::Field fields[] = {
    {"latitude", "Latitude", ConfigPortal::Type::Number},
    {"longitude", "Longitude", ConfigPortal::Type::Number},
};

Preferences preferences;
ConfigPortal portal(preferences, fields, sizeof(fields) / sizeof(fields[0]));
bool setupReady = false;

bool setupButtonPressed() {
  static bool lastReading = false;
  static bool stablePressed = false;
  static unsigned long changedAt = 0;
  const bool pressed = digitalRead(setupButtonPin) == LOW;
  const unsigned long now = millis();
  if (pressed != lastReading) {
    lastReading = pressed;
    changedAt = now;
  }
  if (pressed == stablePressed || now - changedAt < debounceMs) {
    return false;
  }
  stablePressed = pressed;
  return pressed;
}

void printPortalAddress() {
  Serial.printf("Join %s and open http://%s/\n", portalSsid,
                portal.address().toString().c_str());
}

}

void setup() {
  Serial.begin(115200);
  pinMode(setupButtonPin, INPUT_PULLUP);
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, HIGH);
  delay(2000);

  esp32common::printDeviceInfo();

  esp_sntp_set_time_sync_notification_cb([](timeval *time) {
    tm utc;
    char timestamp[32];
    if (gmtime_r(&time->tv_sec, &utc) &&
        strftime(timestamp, sizeof(timestamp), "%Y-%m-%dT%H:%M:%SZ", &utc)) {
      Serial.printf("NTP synchronized: %s\n", timestamp);
    }
  });
  WiFi.onEvent([](arduino_event_id_t) {
    configTzTime("UTC0", "pool.ntp.org", "time.cloudflare.com");
  }, ARDUINO_EVENT_WIFI_STA_GOT_IP);

  setupReady = preferences.begin("aurora-settings") && portal.begin(portalSsid, portalPassword);
  if (!setupReady) {
    Serial.println("Could not start the configuration portal.");
    return;
  }
  if (portal.isOpen()) {
    printPortalAddress();
  }
}

void loop() {
  portal.handleClient();
  digitalWrite(LED_BUILTIN, WiFi.isConnected() ? LOW : HIGH);
  if (setupReady && setupButtonPressed()) {
    if (portal.isOpen()) {
      portal.end();
      Serial.println("Setup hotspot closed.");
    } else if (portal.open(portalSsid, portalPassword)) {
      printPortalAddress();
    } else {
      Serial.println("Could not start the configuration portal.");
    }
  }
  delay(2);
}

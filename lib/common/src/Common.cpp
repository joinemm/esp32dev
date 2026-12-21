#include "Common.h"

#include <Arduino.h>
#include <cstdarg>
#include <ctime>

namespace esp32common {

bool setupButtonPressed() {
  static bool lastReading = false;
  static bool stablePressed = false;
  static unsigned long changedAt = 0;
  const bool pressed = digitalRead(0) == LOW;
  const unsigned long now = millis();
  if (pressed != lastReading) {
    lastReading = pressed;
    changedAt = now;
  }
  if (pressed == stablePressed || now - changedAt < 25) {
    return false;
  }
  stablePressed = pressed;
  return pressed;
}

void logMessage(const char *format, ...) {
  char timestamp[32];
  const time_t now = time(nullptr);
  tm local;
  if (now >= 1704067200 && localtime_r(&now, &local)) {
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S %Z", &local);
  } else {
    snprintf(timestamp, sizeof(timestamp), "+%lu ms", millis());
  }

  char message[512];
  va_list args;
  va_start(args, format);
  vsnprintf(message, sizeof(message), format, args);
  va_end(args);
  Serial.printf("%s  %s\n", timestamp, message);
}

void printDeviceInfo() {
  logMessage("%s rev %u  |  %u cores at %u MHz  |  %u bytes flash",
             ESP.getChipModel(), static_cast<unsigned>(ESP.getChipRevision()),
             static_cast<unsigned>(ESP.getChipCores()),
             static_cast<unsigned>(ESP.getCpuFreqMHz()),
             static_cast<unsigned>(ESP.getFlashChipSize()));
}

} // namespace esp32common

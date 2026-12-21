#pragma once

namespace esp32common {

// Active-low BOOT button on GPIO0.
bool setupButtonPressed();
void logMessage(const char *format, ...) __attribute__((format(printf, 1, 2)));
void printDeviceInfo();

} // namespace esp32common

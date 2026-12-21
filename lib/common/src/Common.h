#pragma once

namespace esp32common {

void logMessage(const char *format, ...) __attribute__((format(printf, 1, 2)));
void printDeviceInfo();

} // namespace esp32common

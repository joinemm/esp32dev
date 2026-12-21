#pragma once

namespace esp32common {

constexpr char finnishTimeZone[] = "EET-2EEST,M3.5.0/3,M10.5.0/4";

// Register once before Wi-Fi starts. The timezone must outlive the callback.
void startNtp(const char *timeZone);
bool clockReady();

} // namespace esp32common

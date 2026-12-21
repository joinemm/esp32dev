#pragma once

#include "Clouds.h"
#include "Https.h"
#include "WeatherRoot.h"

namespace esp32common {

inline bool fetchClouds(double latitude, double longitude, Clouds &clouds) {
  char url[200];
  snprintf(url, sizeof(url),
           "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
           "&current=cloud_cover,cloud_cover_low,cloud_cover_mid,cloud_cover_"
           "high&timeformat=unixtime",
           latitude, longitude);
  return getHttps(url, weatherRoot, [&](esp32common::HttpsBody &input) {
    return readClouds(input, clouds);
  });
}

} // namespace esp32common

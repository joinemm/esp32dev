#pragma once

#include <ArduinoJson.h>
#include <ctime>

namespace esp32common {

struct Clouds {
  time_t timestamp;
  int total, low, mid, high;

  bool fresh(time_t now) const {
    return timestamp > 0 && now >= timestamp && now - timestamp < 15 * 60;
  }
};

template <typename Input> bool readClouds(Input &input, Clouds &out) {
  JsonDocument doc;
  if (deserializeJson(doc, input))
    return false;
  JsonObjectConst data = doc["current"];
  if (!data["time"].is<time_t>())
    return false;
  for (const char *key : {"cloud_cover", "cloud_cover_low", "cloud_cover_mid",
                          "cloud_cover_high"}) {
    if (!data[key].is<unsigned>() || data[key].as<unsigned>() > 100)
      return false;
  }
  out = {data["time"].as<time_t>(), data["cloud_cover"].as<int>(),
         data["cloud_cover_low"].as<int>(), data["cloud_cover_mid"].as<int>(),
         data["cloud_cover_high"].as<int>()};
  return true;
}

} // namespace esp32common

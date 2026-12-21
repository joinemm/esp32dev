#pragma once

#include <ArduinoJson.h>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>

namespace energy {
constexpr int quarter = 900;
constexpr int points = 48;

inline time_t quarterStart(time_t now) { return now - now % quarter; }

// API timestamps are UTC even when the local clock changes.
inline time_t parseStart(const char *text) {
  if (!text || strlen(text) != 24)
    return -1;
  tm date{};
  const char *suffix = strptime(text, "%Y-%m-%dT%H:%M", &date);
  if (!suffix || strcmp(suffix, ":00.000Z") || date.tm_min % 15)
    return -1;
  using namespace std::chrono;
  const auto day = year{date.tm_year + 1900} / (date.tm_mon + 1) / date.tm_mday;
  if (!day.ok())
    return -1;
  char normalized[25];
  if (!strftime(normalized, sizeof(normalized), "%Y-%m-%dT%H:%M:00.000Z",
                &date) ||
      strcmp(normalized, text))
    return -1;
  return duration_cast<seconds>(sys_days{day}.time_since_epoch()).count() +
         date.tm_hour * 3600 + date.tm_min * 60;
}

struct PriceScale {
  double ceiling = 30;

  // Porssisahko.net chart hue, normalized to one turn at zero price.
  uint32_t color(double price) const {
    if (!std::isfinite(price) || !std::isfinite(ceiling) || ceiling <= 0)
      return 0;
    const double level = std::fmin(price / ceiling, 1.0);
    const double hue = 110 - level * (170.0 * 30 / 33);
    if (!std::isfinite(hue))
      return 0;

    // CSS HSL to RGB at 80% saturation and 40% lightness.
    const auto channel = [hue](int offset) -> uint32_t {
      const double k = std::fmod(hue / 30 + offset + 12, 12);
      const double ramp = std::fmax(-1, std::fmin(1, std::fmin(k - 3, 9 - k)));
      return std::lround(255 * (0.4 - 0.32 * ramp));
    };
    return (channel(0) << 16) | (channel(8) << 8) | channel(4);
  }
};

class Prices {
  static constexpr int count = 4 * points;
  struct Slot {
    time_t start = -1;
    double price = NAN;
  };
  Slot slots[count];

  static int index(time_t start) { return (start / quarter) % count; }

public:
  template <typename Input> bool update(Input &input, time_t now) {
    JsonDocument document;
    if (deserializeJson(document, input))
      return false;
    const time_t current = quarterStart(now);
    bool updated = false;
    for (JsonObjectConst row : document["prices"].as<JsonArrayConst>()) {
      const time_t start = parseStart(row["startDate"]);
      const double price = row["price"].as<double>();
      if (start < current || start >= current + 48 * 3600 ||
          !row["price"].is<double>() || !std::isfinite(price))
        continue;
      slots[index(start)] = {start, price};
      updated = true;
    }
    return updated;
  }

  double average(time_t start, int quarters = 1) const {
    double sum = 0;
    for (int i = 0; i < quarters; ++i, start += quarter) {
      const Slot &slot = slots[index(start)];
      if (slot.start != start)
        return NAN;
      sum += slot.price;
    }
    return sum / quarters;
  }
};

// The sign takes one digit. The decimal point shares the preceding digit.
struct Digits {
  char cells[4][3] = {"-", "-", "-", "-"};
  explicit Digits(double price) {
    if (!std::isfinite(price))
      return;
    if (std::abs(price) < 0.005 && std::signbit(price))
      price = 0;
    char text[8];
    for (int decimals = 3; decimals >= 0; --decimals) {
      if (snprintf(text, sizeof(text), "%.*f", decimals, price) !=
          (decimals ? 5 : 4))
        continue;
      const char *p = text;
      for (auto &cell : cells) {
        cell[0] = *p++;
        if (*p == '.')
          cell[1] = *p++;
      }
      break;
    }
  }
};
} // namespace energy

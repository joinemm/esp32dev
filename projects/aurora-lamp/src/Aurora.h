#pragma once

#include <ArduinoJson.h>
#include <cmath>
#include <cstring>
#include <ctime>

namespace aurora {

struct Station {
  const char *code;
  double latitude, longitude;
  int moderate, high;
};

// FMI IMAGE coordinates and supportedStations thresholds from
// https://cdn.fmi.fi/apps/magnetic-disturbance-observation-graphs/
constexpr Station stations[] = {
    {"KEV", 69.76, 27.01, 55, 165}, {"SOD", 67.37, 26.63, 74, 290},
    {"KIL", 69.05, 20.79, 61, 210}, {"IVA", 68.56, 27.29, 72, 275},
    {"MUO", 68.02, 23.53, 75, 300}, {"PEL", 66.90, 24.08, 73, 285},
    {"RAN", 65.90, 26.41, 70, 240}, {"OUJ", 64.52, 27.23, 68, 200},
    {"MEK", 62.77, 30.97, 64, 150}, {"HAN", 62.25, 26.60, 63, 140},
    {"NUR", 60.50, 24.65, 60, 120}, {"TAR", 58.26, 26.46, 55, 100},
};

struct Observation {
  time_t timestamp = 0;
  const Station *station = nullptr;
  double index = 0;
  double trend = NAN;

  bool fresh(time_t now) const {
    return timestamp > 0 && timestamp <= now && now - timestamp <= 20 * 60;
  }

  const char *activity() const {
    if (index >= station->high)
      return "high";
    return index >= station->moderate ? "moderate" : "low";
  }
};

constexpr char finnishTimeZone[] = "EET-2EEST,M3.5.0/3,M10.5.0/4";

// FMI encodes Finnish wall time as UTC. Use the device's Finnish time zone
// to resolve daylight saving for each sample, including across clock changes.
inline time_t chartTime(time_t utc) {
  tm local;
  localtime_r(&utc, &local);
  return utc + (local.tm_isdst > 0 ? 3 : 2) * 3600;
}

constexpr size_t stationCount = sizeof(stations) / sizeof(stations[0]);
using Samples = Observation[stationCount];

struct Relevance {
  double local;
  double north;
};

// FMI recommends favoring similar latitudes because auroras extend east-west.
// These Gaussian scales are heuristics for Finland, not calibrated ranges.
inline Relevance relevance(double latitude, double longitude,
                           const Station &s) {
  constexpr double rad = 3.141592653589793 / 180;
  constexpr double kmPerDegree = 6371 * rad;
  const double north = (s.latitude - latitude) * kmPerDegree;
  const double east = remainder(s.longitude - longitude, 360.0) * kmPerDegree *
                      cos((s.latitude + latitude) * rad / 2);
  const double y = north / 100;
  const double x = east / 200;
  const double weight = exp(-0.5 * (x * x + y * y));
  // Cosine of the local bearing, excluding southern and coincident stations.
  return {weight, north > 0 ? weight * north / hypot(north, east) : 0};
}

// Opening bracket already consumed. Bound memory even for malformed rows.
template <typename Input>
bool readPair(Input &input, int64_t &stamp, double &r) {
  char pair[48] = {'['};
  size_t length = 1;
  while (pair[length - 1] != ']') {
    int c = input.read();
    if (c < 0 || length == sizeof(pair))
      return false;
    pair[length++] = c;
  }
  JsonDocument row;
  if (deserializeJson(row, pair, length) || row.size() != 2 ||
      !row[0].is<int64_t>())
    return false;
  stamp = row[0].as<int64_t>();
  r = row[1].is<double>() ? row[1].as<double>() : NAN;
  return true;
}

// Consume the fixed {"CODE":{"dataSeries":[[milliseconds,R],...]}} envelope
// and decode one bounded pair at a time. Never accumulate the full day's JSON.
template <typename Input>
bool readSeries(Input &input, time_t now, Samples &samples) {
  auto next = [&]() {
    int c;
    do {
      c = input.read();
    } while (c == ' ' || c == '\n' || c == '\r' || c == '\t');
    return c;
  };
  auto expect = [&](const char *text) {
    while (*text)
      if (next() != *text++)
        return false;
    return true;
  };

  // Four five-minute slots of allowed delay plus six intervals for trend.
  constexpr int slots = 11;
  const time_t latest = now - now % 300;
  time_t wall[slots];
  for (int i = 0; i < slots; ++i)
    wall[i] = chartTime(latest - i * 300);

  // At the autumn rollback the first occurrence of a repeated timestamp
  // is an hour old. Only a second row can establish a fresh reading.
  bool repeated[slots];
  for (int i = 0; i < slots; ++i)
    repeated[i] = wall[i] == chartTime(latest - i * 300 - 3600);

  for (auto &sample : samples)
    sample = {};
  if (!expect("{"))
    return false;
  int delimiter;
  do {
    if (!expect("\""))
      return false;
    char code[4]{};
    for (int i = 0; i < 3; ++i) {
      const int c = input.read();
      if (c < 'A' || c > 'Z')
        return false;
      code[i] = c;
    }
    if (!expect("\":{\"dataSeries\":["))
      return false;

    bool seen[slots]{};
    double values[slots];
    for (double &value : values)
      value = NAN;
    delimiter = next();
    while (delimiter != ']') {
      if (delimiter != '[')
        return false;
      int64_t stamp;
      double r;
      if (!readPair(input, stamp, r))
        return false;
      for (int i = 0; i < slots; ++i) {
        if (stamp != int64_t(wall[i]) * 1000)
          continue;
        if (repeated[i] && !seen[i]) {
          seen[i] = true;
          break;
        }
        values[i] = std::isfinite(r) && r >= 0 ? r : NAN;
        break;
      }
      delimiter = next();
      if (delimiter == ']')
        break;
      if (delimiter != ',')
        return false;
      delimiter = next();
      if (delimiter == ']')
        return false;
    }
    if (!expect("}"))
      return false;
    for (size_t s = 0; s < stationCount; ++s) {
      if (strcmp(code, stations[s].code))
        continue;
      for (int i = 0; i + 6 < slots; ++i) {
        if (!std::isfinite(values[i]))
          continue;
        Observation &o = samples[s];
        o.station = &stations[s];
        o.timestamp = latest - i * 300;
        o.index = values[i];
        bool complete = true;
        for (int j = i + 1; j <= i + 6; ++j)
          complete &= std::isfinite(values[j]);
        if (complete)
          o.trend = values[i] - values[i + 6];
        break;
      }
    }
    delimiter = next();
  } while (delimiter == ',');
  return delimiter == '}';
}

} // namespace aurora

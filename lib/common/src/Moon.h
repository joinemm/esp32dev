#pragma once

#include <cmath>
#include <ctime>

namespace esp32common {

struct Moon {
  double elevation;    // degrees above local horizon
  double illumination; // fraction of disk
};

// Low-order orbital terms as in SunCalc's moonCoords and solarMeanAnomaly.
// Geometric altitude with approximate lunar parallax, no refraction.
inline Moon moonPosition(time_t utc, double latitude, double longitude) {
  constexpr double rad = 3.141592653589793 / 180;
  const double days = (double(utc) - 946728000) / 86400; // J2000 noon
  const double anomaly = (134.963 + 13.064993 * days) * rad;
  const double lon = (218.316 + 13.176396 * days + 6.289 * sin(anomaly)) * rad;
  const double lat = 5.128 * rad * sin((93.272 + 13.229350 * days) * rad);
  const double tilt = 23.439 * rad;
  const double ra =
      atan2(sin(lon) * cos(tilt) - tan(lat) * sin(tilt), cos(lon));
  const double dec =
      asin(sin(lat) * cos(tilt) + cos(lat) * sin(tilt) * sin(lon));
  const double hour = (280.16 + 360.9856235 * days + longitude) * rad - ra;
  const double alt = asin(sin(latitude * rad) * sin(dec) +
                          cos(latitude * rad) * cos(dec) * cos(hour));
  const double solarAnomaly = (357.5291 + 0.98560028 * days) * rad;
  const double sun = solarAnomaly + (282.9372 + 1.915 * sin(solarAnomaly) +
                                     0.020 * sin(2 * solarAnomaly)) *
                                        rad;
  return {alt / rad - 0.95 * cos(alt), (1 - cos(lat) * cos(lon - sun)) / 2};
}

} // namespace esp32common

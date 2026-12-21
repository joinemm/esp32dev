#pragma once

#include <cmath>
#include <ctime>

namespace esp32common {

// Approximate solar elevation in degrees using NOAA's fractional-year
// equations.
inline double solarElevation(const tm &utc, double latitude, double longitude) {
  constexpr double rad = 3.141592653589793 / 180;
  const double hours = utc.tm_hour + utc.tm_min / 60.0;
  const double year = 360 * rad / 365 * (utc.tm_yday + (hours - 12) / 24);
  const double correction =
      229.18 * (0.000075 + 0.001868 * cos(year) - 0.032077 * sin(year) -
                0.014615 * cos(2 * year) - 0.040849 * sin(2 * year));
  const double decl = 0.006918 - 0.399912 * cos(year) + 0.070257 * sin(year) -
                      0.006758 * cos(2 * year) + 0.000907 * sin(2 * year) -
                      0.002697 * cos(3 * year) + 0.00148 * sin(3 * year);
  const double angle = ((hours - 12) * 15 + longitude + correction / 4) * rad;
  return asin(sin(latitude * rad) * sin(decl) +
              cos(latitude * rad) * cos(decl) * cos(angle)) /
         rad;
}

} // namespace esp32common

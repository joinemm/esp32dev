#pragma once

#include "Aurora.h"
#include <Clouds.h>
#include <Moon.h>

namespace aurora {

// Heuristic adaptation of the two stages in arXiv:2605.24038v2.
// Scores are points, not calibrated probabilities.
inline double activityScore(const Observation &o) {
  const double yellow = o.station->moderate;
  const double red = o.station->high;
  if (o.index < yellow)
    return 40 * o.index / yellow;
  if (o.index < red)
    return 40 + 40 * (o.index - yellow) / (red - yellow);
  return fmin(100, 80 + 40 * (o.index / red - 1));
}

struct Observations {
  Observation primary;
  Observation north;
  double activity = 0;
  double coverage = 0;
};

inline Observations estimateActivity(const Samples &samples, double latitude,
                                     double longitude, time_t now) {
  Observations result;
  double total = 0;
  double best = 0;
  for (const auto &o : samples) {
    if (!o.fresh(now))
      continue;
    const auto weight = relevance(latitude, longitude, *o.station);
    if (weight.local > best) {
      best = weight.local;
      result.primary = o;
    }

    // Normalize each station before blending. A red-threshold change over
    // 30 minutes can shift that station's score by at most five points.
    double score = activityScore(o);
    if (std::isfinite(o.trend)) {
      score += fmax(-5, fmin(5, 5 * o.trend / o.station->high));
      score = fmin(100, fmax(0, score));
    }
    result.activity += weight.local * score;
    total += weight.local;
    // Each additional station fills a fraction of the remaining coverage.
    result.coverage += (1 - result.coverage) * weight.local;
  }
  if (total == 0)
    return result;
  result.activity /= total;

  // Separate advisory. Require at least half the yellow score after
  // directional weighting so distant stations cannot win by default.
  double strongestNorth = 0;
  for (const auto &o : samples) {
    if (!o.fresh(now) || o.station == result.primary.station ||
        o.index < o.station->moderate)
      continue;
    const auto weight = relevance(latitude, longitude, *o.station);
    const double signal = weight.north * activityScore(o);
    if (signal >= 20 && signal > strongestNorth) {
      strongestNorth = signal;
      result.north = o;
    }
  }
  return result;
}

inline double observingScore(const esp32common::Clouds &clouds, double sun,
                             esp32common::Moon moon) {
  const double darkness = fmin(1, fmax(0, (-sun - 6) / 12));
  // Avoid adding overlapping layers. Thin high cloud gets less weight.
  const double cover =
      fmax(0.5 * clouds.total,
           fmax(clouds.low, fmax(0.9 * clouds.mid, 0.7 * clouds.high))) /
      100;
  const double moonlight =
      moon.illumination * fmax(0, sin(moon.elevation * 0.017453292519943295));
  return 100 * darkness * (1 - cover * cover) * (1 - 0.25 * moonlight);
}

struct Viewing {
  double conditions, score;
  bool alert;

  const char *recommendation() const {
    if (alert)
      return "go outside now";
    if (score >= 50)
      return "likely";
    return score >= 25 ? "possible" : "unlikely";
  }
};

class Monitor {
  Observation last{};
  bool active = false;

public:
  void reset() {
    last = {};
    active = false;
  }

  Viewing evaluate(const Observations &observations,
                   const esp32common::Clouds &clouds, double sun,
                   esp32common::Moon moon) {
    const auto &o = observations.primary;
    if (last.station != o.station || o.timestamp < last.timestamp ||
        o.timestamp - last.timestamp > 300)
      active = false;
    last = o;

    const double conditions = observingScore(clouds, sun, moon);
    const double score = observations.activity * conditions / 100;
    // Sparse coverage raises both alert thresholds by up to one activity
    // band (40 points). Keep the 15-point hysteresis gap intact.
    const double penalty = 40 * (1 - observations.coverage);
    active = active ? score >= 55 + penalty
                    : score >= 70 + penalty && o.index >= o.station->high;
    return {conditions, score, active};
  }
};

} // namespace aurora

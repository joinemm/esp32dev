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

constexpr double possibleScore = 25;

struct Observations {
  Observation primary;
  Observation north;
  double activity = 0;
  double coverage = 0;

  // Even ideal conditions must be able to reach "possible".
  bool sufficientCoverage() const {
    return 100 * sqrt(coverage) >= possibleScore;
  }
};

inline Observations estimateActivity(const Samples &samples, double latitude,
                                     double longitude, time_t now) {
  Observations result;
  double total = 0;
  double best = -1; // Zero weight still means a fresh station reported.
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
    return score >= possibleScore ? "possible" : "unlikely";
  }
};

struct AlertThresholds {
  double start = 70;
  double keep = 55;

  bool valid() const { return keep >= 0 && keep <= start && start <= 100; }
};

class Monitor {
  AlertThresholds thresholds;
  Observation last{};
  time_t lastEvaluation = 0;
  bool active = false;

public:
  void reset() {
    last = {};
    active = false;
  }

  Viewing evaluate(const Observations &observations,
                   const esp32common::Clouds &clouds, double sun,
                   esp32common::Moon moon, time_t now,
                   AlertThresholds settings = {}) {
    if (settings.start != thresholds.start ||
        settings.keep != thresholds.keep) {
      thresholds = settings;
      reset();
    }
    // Allow 30 seconds of network jitter on the device clock only.
    constexpr int maxGap = 10 * 60;
    const auto &o = observations.primary;
    if (last.station != o.station || o.timestamp < last.timestamp ||
        o.timestamp - last.timestamp > maxGap || now < lastEvaluation ||
        now - lastEvaluation > maxGap + 30)
      active = false;
    last = o;
    lastEvaluation = now;

    const double conditions = observingScore(clouds, sun, moon);
    const double score =
        observations.activity * conditions / 100 * sqrt(observations.coverage);
    active = active ? score >= thresholds.keep
                    : score > thresholds.start && o.index >= o.station->high;
    return {conditions, score, active};
  }
};

} // namespace aurora

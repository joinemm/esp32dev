#include "Viewing.h"
#include <cstdlib>
#include <sstream>
#include <unity.h>

using namespace aurora;

void decode(time_t now, const char *rows, Observation &out) {
  std::istringstream input(std::string(R"({"KEV":{"dataSeries":[)") + rows +
                           "]}}");
  struct Reader {
    std::istream &input;
    int read() { return input.get(); }
  } reader{input};
  Samples samples{};
  TEST_ASSERT_TRUE(readSeries(reader, now, samples));
  out = samples[0];
}

void setUp() {}
void tearDown() {}

// 2026 transitions at 01:00 UTC. FMI numbers encode Finnish local time.
constexpr time_t spring = 1774746000, autumn = 1792890000;

void test_spring_clock_change() {
  TEST_ASSERT_TRUE(chartTime(spring - 300) == spring - 300 + 7200);
  TEST_ASSERT_TRUE(chartTime(spring) == spring + 10800);
  Observation reading;
  decode(spring, "[1774752900000,40]", reading);
  TEST_ASSERT_EQUAL_INT64(spring - 300, reading.timestamp);
  decode(spring, "[1774756800000,50]", reading);
  TEST_ASSERT_EQUAL_INT64(spring, reading.timestamp);
}

void test_autumn_clock_change() {
  TEST_ASSERT_TRUE(chartTime(autumn - 300) == autumn - 300 + 10800);
  TEST_ASSERT_TRUE(chartTime(autumn) == autumn + 7200);
  Observation reading;
  decode(autumn - 3600, "[1792897200000,20]", reading);
  TEST_ASSERT_TRUE(reading.index == 20);
  decode(autumn, "[1792897200000,20]", reading);
  TEST_ASSERT_NULL(reading.station);
  decode(autumn, "[1792897200000,20],[1792897200000,80]", reading);
  TEST_ASSERT_EQUAL_INT64(autumn, reading.timestamp);
  TEST_ASSERT_TRUE(reading.index == 80);
}

void test_distant_station_coverage() {
  Samples samples{};
  samples[0] = {spring, &stations[0], 300};
  TEST_ASSERT_TRUE(
      !estimateActivity(samples, 60.17, 24.94, spring).sufficientCoverage());
  const auto distant = estimateActivity(samples, -40, 25, spring);
  TEST_ASSERT_TRUE(distant.primary.station && !distant.sufficientCoverage());
}

Observations localActivity() {
  Samples samples{};
  samples[0] = {spring, &stations[0], 300};
  return estimateActivity(samples, 69.76, 27.01, spring);
}

void test_coverage_scales_visibility() {
  auto obs = localActivity();
  Monitor monitor;
  auto evaluate = [&](time_t now) {
    return monitor.evaluate(obs, {}, -20, {}, now);
  };
  obs.coverage = 0.06;
  TEST_ASSERT_TRUE(!obs.sufficientCoverage());
  obs.coverage = 0.0625;
  TEST_ASSERT_TRUE(obs.sufficientCoverage() && evaluate(spring).score == 25);
  obs.coverage = 0.25;
  TEST_ASSERT_TRUE(evaluate(spring).score == 50 && !evaluate(spring).alert);
}

void test_alert_continuity() {
  auto obs = localActivity();
  Monitor monitor;
  auto evaluate = [&](time_t now) {
    return monitor.evaluate(obs, {}, -20, {}, now);
  };
  TEST_ASSERT_TRUE(evaluate(spring).alert);
  obs.activity = 60;
  obs.primary.timestamp += 600;
  TEST_ASSERT_TRUE(evaluate(spring + 605).alert);
  obs.primary.timestamp += 900;
  TEST_ASSERT_TRUE(!evaluate(spring + 1500).alert);
  obs.activity = 100;
  TEST_ASSERT_TRUE(evaluate(spring + 1500).alert);
  obs.activity = 60;
  TEST_ASSERT_TRUE(!evaluate(spring + 2400).alert);
}

void test_threshold_validation() {
  TEST_ASSERT_TRUE((AlertThresholds{100, 100}.valid()));
  TEST_ASSERT_TRUE((!AlertThresholds{101, 55}.valid()));
  TEST_ASSERT_TRUE((AlertThresholds{70, 0}.valid()));
  TEST_ASSERT_TRUE((!AlertThresholds{70, -1}.valid()));
  TEST_ASSERT_TRUE((!AlertThresholds{60, 65}.valid()));
}

void test_custom_thresholds() {
  auto obs = localActivity();
  Monitor monitor;
  auto custom = [&](double score, AlertThresholds thresholds) {
    obs.activity = score;
    return monitor.evaluate(obs, {}, -20, {}, spring, thresholds).alert;
  };
  const AlertThresholds strict{85, 65};
  TEST_ASSERT_TRUE(!custom(80, strict));
  TEST_ASSERT_TRUE(!custom(85, strict));
  TEST_ASSERT_TRUE(custom(86, strict));
  TEST_ASSERT_TRUE(custom(65, strict));
  TEST_ASSERT_TRUE(!custom(64, strict));
  TEST_ASSERT_TRUE(!custom(100, {100, 55}));
  TEST_ASSERT_TRUE(custom(61, {60, 45}));
  TEST_ASSERT_TRUE(
      !custom(60, {70, 45})); // Changing settings clears the prior alert.
  obs.primary.index = obs.primary.station->high - 1;
  TEST_ASSERT_TRUE(!custom(80, {60, 45}));
}

int main() {
  setenv("TZ", finnishTimeZone, 1);
  tzset();
  UNITY_BEGIN();
  RUN_TEST(test_spring_clock_change);
  RUN_TEST(test_autumn_clock_change);
  RUN_TEST(test_distant_station_coverage);
  RUN_TEST(test_coverage_scales_visibility);
  RUN_TEST(test_alert_continuity);
  RUN_TEST(test_threshold_validation);
  RUN_TEST(test_custom_thresholds);
  return UNITY_END();
}

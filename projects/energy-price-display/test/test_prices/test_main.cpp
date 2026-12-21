#include "Prices.h"
#include <Ntp.h>
#include <cstdlib>
#include <string>
#include <unity.h>

void setUp() {}
void tearDown() {}

constexpr time_t first = 1735689600;
constexpr char sample[] = R"({"prices":[
  {"startDate":"2025-01-01T00:45:00.000Z","price":8},
  {"startDate":"2025-01-01T00:15:00.000Z","price":2},
  {"startDate":"2025-01-01T00:00:00.000Z","price":-1.25},
  {"startDate":"2025-01-01T00:30:00.000Z","price":0},
  {"startDate":"2025-01-01T01:00:00.000Z","price":null}
]})";

void test_intervals() {
  energy::Prices prices;
  TEST_ASSERT_TRUE(prices.update(sample, first + 899));
  TEST_ASSERT_EQUAL_FLOAT(-1.25,
                          prices.average(energy::quarterStart(first + 899)));
  TEST_ASSERT_EQUAL_FLOAT(2, prices.average(energy::quarterStart(first + 900)));
  TEST_ASSERT_EQUAL_FLOAT(0.375, prices.average(first, 2));
  TEST_ASSERT_EQUAL_FLOAT(2.1875, prices.average(first, 4));
  TEST_ASSERT_TRUE(std::isnan(prices.average(first + 900, 4)));
  TEST_ASSERT_TRUE(std::isnan(prices.average(first + 48 * 3600)));
}

void test_cache() {
  energy::Prices prices;
  TEST_ASSERT_TRUE(prices.update(sample, first));
  TEST_ASSERT_FALSE(prices.update("{", first));
  TEST_ASSERT_FALSE(prices.update(sample, first + 3600));
  TEST_ASSERT_EQUAL_FLOAT(-1.25, prices.average(first));
  TEST_ASSERT_EQUAL(-1, energy::parseStart("2025-02-30T00:00:00.000Z"));
  TEST_ASSERT_EQUAL(-1, energy::parseStart("2025-01-01T00:03:00.000Z"));
}

void checkDigits(double price, const char *expected) {
  energy::Digits digits(price);
  std::string text;
  for (const auto &cell : digits.cells)
    text += cell;
  TEST_ASSERT_EQUAL_STRING(expected, text.c_str());
}

void test_display() {
  checkDigits(NAN, "----");
  checkDigits(0, "0.000");
  checkDigits(-1.25, "-1.25");
  checkDigits(9.9999, "10.00");
  checkDigits(13.25, "13.25");
  checkDigits(-45.6, "-45.6");
  checkDigits(123.4, "123.4");
  checkDigits(-1000, "----");
}

void test_colors() {
  const energy::PriceScale scale;
  TEST_ASSERT_EQUAL_HEX32(0x1eb814, scale.color(-1.25));
  TEST_ASSERT_EQUAL_HEX32(0x30b814, scale.color(0));
  TEST_ASSERT_EQUAL_HEX32(0x76b814, scale.color(5));
  TEST_ASSERT_EQUAL_HEX32(0xb8b314, scale.color(10));
  TEST_ASSERT_EQUAL_HEX32(0xb86d14, scale.color(15));
  TEST_ASSERT_EQUAL_HEX32(0xb82714, scale.color(20));
  TEST_ASSERT_EQUAL_HEX32(0xb81448, scale.color(25));
  TEST_ASSERT_EQUAL_HEX32(0xb8148e, scale.color(30));
  TEST_ASSERT_EQUAL_HEX32(0xb8148e, scale.color(40));
  TEST_ASSERT_EQUAL_HEX32(0, scale.color(NAN));
}

void test_custom_scale() {
  const energy::PriceScale scale{20};
  TEST_ASSERT_EQUAL_HEX32(0xb86d14, scale.color(10));
  TEST_ASSERT_EQUAL_HEX32(0xb8148e, scale.color(20));
  TEST_ASSERT_EQUAL_HEX32(0xb8148e, scale.color(25));
  const energy::PriceScale invalid{0};
  TEST_ASSERT_EQUAL_HEX32(0, invalid.color(5));
}

int main() {
  setenv("TZ", esp32common::finnishTimeZone, 1);
  tzset();
  UNITY_BEGIN();
  RUN_TEST(test_intervals);
  RUN_TEST(test_cache);
  RUN_TEST(test_display);
  RUN_TEST(test_colors);
  RUN_TEST(test_custom_scale);
  return UNITY_END();
}

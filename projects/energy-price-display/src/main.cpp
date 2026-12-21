#include "PriceRoot.h"
#include "Prices.h"
#include <Arduino.h>
#include <Common.h>
#include <ConfigPortal.h>
#include <DFRobot_LedDisplayModule.h>
#include <Https.h>
#include <Ntp.h>
#include <Preferences.h>
#include <WiFi.h>
#include <Wire.h>
#include <atomic>

namespace {
using esp32common::ConfigPortal;
using esp32common::logMessage;
constexpr char url[] = "https://api.porssisahko.net/v2/latest-prices.json";
constexpr char ssid[] = "Energy Price Setup";
constexpr char password[] = "energy-setup";
DFRobot_LedDisplayModule display(&Wire, 0x48);
Preferences preferences;
enum Field { Margin, Hours, Brightness, Ceiling, FieldCount };
constexpr energy::PriceScale defaults{};
ConfigPortal::Field fields[FieldCount] = {
    {"margin", "Retailer margin incl. VAT (c/kWh, default 0)",
     ConfigPortal::Type::Number},
    {"hours", "Forecast hours (12, 24 or 48, default 48)",
     ConfigPortal::Type::Number},
    {"brightness", "Display brightness (1-8, default 8)",
     ConfigPortal::Type::Number},
    {"colorCeiling", "Color scale ceiling (c/kWh, default 30)",
     ConfigPortal::Type::Number},
};

const char *validate(const ConfigPortal::SubmittedValue *values) {
  const auto &hours = values[Hours];
  if (!hours.text.isEmpty() && hours.number != 12 && hours.number != 24 &&
      hours.number != 48)
    return "Choose 12, 24 or 48 hours.";
  const auto &level = values[Brightness];
  if (!level.text.isEmpty() && (level.number < 1 || level.number > 8 ||
                                level.number != std::floor(level.number)))
    return "Choose a whole brightness level from 1 to 8.";
  const auto &ceiling = values[Ceiling];
  if (!ceiling.text.isEmpty() && ceiling.number <= 0)
    return "The color scale ceiling must be above zero.";
  return nullptr;
}

ConfigPortal portal(preferences, fields, FieldCount, validate);
bool setupReady = false;
bool displayReady = false;
energy::Prices prices;
energy::PriceScale scale;
double margin = 0;
int hours = 48;
int brightness = 8;
bool redraw = true;

void readSettings() {
  scale.ceiling = preferences.getDouble("colorCeiling", defaults.ceiling);
  margin = preferences.getDouble("margin", 0);
  hours = preferences.getDouble("hours", 48);
  brightness = preferences.getDouble("brightness", 8);
  if (displayReady)
    display.setBrightness(brightness);
  logMessage("Margin %.3f c/kWh | Forecast %d hours | Brightness %d", margin,
             hours, brightness);
  redraw = true;
}

void printAddress() {
  logMessage("Join %s and open http://%s/", ssid,
             portal.address().toString().c_str());
}

void handleSetup() {
  if (!setupReady)
    return;
  const bool wasOpen = portal.isOpen();
  portal.handleClient();
  if (esp32common::setupButtonPressed()) {
    if (portal.isOpen())
      portal.end();
    else if (portal.open(ssid, password))
      printAddress();
    else
      logMessage("Could not open setup hotspot");
  }
  if (wasOpen && !portal.isOpen())
    logMessage("Setup hotspot closed");
}

void show(double price) {
  const energy::Digits digits(price);
  const auto &d = digits.cells;
  display.print(d[0], d[1], d[2], d[3]);
}

void initializeDisplay() {
  static unsigned long lastTry = -1000UL;
  if (!displayReady && millis() - lastTry >= 1000) {
    lastTry = millis();
    displayReady = display.begin(display.e4Bit) == 0;
    if (displayReady) {
      display.setDisplayArea(1, 2, 3, 4);
      display.setBrightness(brightness);
      show(NAN);
      redraw = true;
    } else
      logMessage("Display unavailable. Check power and I2C wiring.");
  }
}

void printForecast(time_t start) {
  const int width = hours / 12;
  logMessage(
      "%d hours | %d minute averages | UTC | c/kWh incl. VAT and margin | RGB",
      hours, width * 15);
  for (int i = 0; i < energy::points; ++i, start += width * energy::quarter) {
    tm utc;
    gmtime_r(&start, &utc);
    char stamp[24];
    strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M", &utc);
    const double price = prices.average(start, width) + margin;
    const auto rgb = static_cast<unsigned>(scale.color(price));
    if (std::isfinite(price))
      Serial.printf("%s  %.3f  #%06X\n", stamp, price, rgb);
    else
      Serial.printf("%s  ----  #000000\n", stamp);
  }
}

// Keep TLS and JSON processing off the portal and display loop. Only the
// worker touches pending while the request is running.
enum class Fetch { Idle, Running, Updated, Failed };
std::atomic<Fetch> fetch{Fetch::Idle};
energy::Prices pending;

void download(void *) {
  const bool ok =
      esp32common::getHttps(url, priceRoot, [](esp32common::HttpsBody &body) {
        return pending.update(body, time(nullptr));
      });
  fetch.store(ok ? Fetch::Updated : Fetch::Failed);
  vTaskDelete(nullptr);
}

void monitorPrices(time_t now) {
  static time_t lastShown = -1;
  static time_t retryAt = 0;
  const time_t start = energy::quarterStart(now);
  const Fetch state = fetch.load();
  if (state == Fetch::Updated || state == Fetch::Failed) {
    if (state == Fetch::Updated) {
      prices = pending;
      redraw = true;
    } else {
      logMessage("Price download failed or contained no usable prices. Keeping "
                 "cache.");
    }
    retryAt = now + (std::isfinite(prices.average(start)) ? 1800 : 300);
    fetch.store(Fetch::Idle);
  }

  const double current = prices.average(start) + margin;
  if (redraw || start != lastShown) {
    if (displayReady)
      show(current);
    if (std::isfinite(current))
      logMessage("Current price %.3f c/kWh", current);
    else
      logMessage("Current price unavailable");
    if (std::isfinite(current) || state == Fetch::Updated || lastShown != -1)
      printForecast(start);
    lastShown = start;
    redraw = false;
  }

  // Tomorrow's prices normally arrive 11 hours before today's market day ends.
  if (now < retryAt || state != Fetch::Idle || portal.isOpen() ||
      !WiFi.isConnected())
    return;
  if (std::isfinite(current) &&
      std::isfinite(prices.average(start + 11 * 3600)))
    return;
  pending = prices;
  fetch.store(Fetch::Running);
  if (xTaskCreate(download, "prices", 12288, nullptr, 1, nullptr) != pdPASS)
    fetch.store(Fetch::Failed);
}
} // namespace

void setup() {
  Serial.begin(115200);
  pinMode(0, INPUT_PULLUP);
  esp32common::startNtp(esp32common::finnishTimeZone);
  setupReady = preferences.begin("energy-price");
  if (setupReady)
    readSettings();
  initializeDisplay();
  portal.onSave(readSettings);
  setupReady = setupReady && portal.begin(ssid, password);
  if (!setupReady)
    logMessage("Could not start setup");
  else if (portal.isOpen())
    printAddress();
}

void loop() {
  initializeDisplay();
  handleSetup();
  if (esp32common::clockReady())
    monitorPrices(time(nullptr));
  delay(10);
}

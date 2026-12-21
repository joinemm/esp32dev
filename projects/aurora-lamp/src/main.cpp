#include "Aurora.h"
#include "FmiRoot.h"
#include "Viewing.h"
#include <Arduino.h>
#include <Common.h>
#include <ConfigPortal.h>
#include <Https.h>
#include <Ntp.h>
#include <OpenMeteo.h>
#include <Preferences.h>
#include <Solar.h>
#include <WiFi.h>
#include <time.h>

namespace {

using esp32common::ConfigPortal;
using esp32common::logMessage;

constexpr char portalSsid[] = "Aurora Lamp Setup";
constexpr char portalPassword[] = "aurora-setup";
constexpr uint8_t setupButtonPin = 0;
constexpr char startKey[] = "alertStart";
constexpr char keepKey[] = "alertKeep";
constexpr aurora::AlertThresholds defaults{};
enum FieldIndex { Latitude, Longitude, Start, Keep, FieldCount };
ConfigPortal::Field fields[FieldCount] = {
    {"latitude", "Latitude", ConfigPortal::Type::Number},
    {"longitude", "Longitude", ConfigPortal::Type::Number},
    {startKey, "Start alert above (0-100, default 70)",
     ConfigPortal::Type::Number},
    {keepKey, "Clear alert below (0-100, default 55)",
     ConfigPortal::Type::Number},
};

const char *validateSettings(const ConfigPortal::SubmittedValue *values) {
  const aurora::AlertThresholds settings{
      values[Start].text.isEmpty() ? defaults.start : values[Start].number,
      values[Keep].text.isEmpty() ? defaults.keep : values[Keep].number};
  return settings.valid() ? nullptr
                          : "Enter visibility scores from 0 to 100. The clear "
                            "threshold cannot exceed the start threshold.";
}

Preferences preferences;
ConfigPortal portal(preferences, fields, FieldCount, validateSettings);
bool setupReady = false;

struct Readings {
  enum class Status {
    InvalidLocation,
    NoObservation,
    InsufficientCoverage,
    NoWeather,
    Ready
  };
  Status status = Status::InvalidLocation;
  aurora::Observations observations;
  esp32common::Clouds clouds{};
  double sun = NAN;
  esp32common::Moon moon{};
  aurora::Viewing view{};
};

Readings getReadings() {
  Readings result;
  const double latitude = preferences.getDouble("latitude", NAN);
  const double longitude = preferences.getDouble("longitude", NAN);
  static aurora::Monitor monitor;
  static esp32common::Clouds clouds{};
  static double lastLat = NAN, lastLon = NAN;
  if (latitude != lastLat || longitude != lastLon) {
    monitor.reset();
    clouds = {};
    lastLat = latitude;
    lastLon = longitude;
  }

  if (!(fabs(latitude) <= 90 && fabs(longitude) <= 180))
    return result;

  aurora::Samples samples{};
  const bool received = esp32common::getHttps(
      "https://cdn.fmi.fi/apps/magnetic-disturbance-observation-graphs/"
      "serve-data.php",
      fmiRoot,
      [&](esp32common::HttpsBody &input) {
        return aurora::readSeries(input, time(nullptr), samples);
      },
      96 * 1024);
  result.status = Readings::Status::NoObservation;
  if (!received)
    return result;

  if (!clouds.fresh(time(nullptr)) &&
      !esp32common::fetchClouds(latitude, longitude, clouds))
    clouds = {};
  const time_t now = time(nullptr);
  result.observations =
      aurora::estimateActivity(samples, latitude, longitude, now);
  if (!result.observations.primary.station)
    return result;
  if (!result.observations.sufficientCoverage()) {
    result.status = Readings::Status::InsufficientCoverage;
    return result;
  }
  if (!clouds.fresh(now)) {
    result.status = Readings::Status::NoWeather;
    return result;
  }

  tm utc;
  gmtime_r(&now, &utc);
  result.clouds = clouds;
  result.sun = esp32common::solarElevation(utc, latitude, longitude);
  result.moon = esp32common::moonPosition(now, latitude, longitude);
  aurora::AlertThresholds thresholds{
      preferences.getDouble(startKey, defaults.start),
      preferences.getDouble(keepKey, defaults.keep)};
  if (!thresholds.valid()) {
    logMessage("Invalid saved alert thresholds. Using defaults.");
    thresholds = defaults;
  }
  result.view = monitor.evaluate(result.observations, clouds, result.sun,
                                 result.moon, now, thresholds);
  result.status = Readings::Status::Ready;
  return result;
}

void printReadings(const Readings &readings) {
  if (readings.status == Readings::Status::InvalidLocation) {
    logMessage("Set latitude and longitude in the setup portal.");
    return;
  }
  if (readings.status == Readings::Status::NoObservation) {
    logMessage("Visibility unknown (no fresh FMI reading)");
    return;
  }

  if (readings.status == Readings::Status::InsufficientCoverage) {
    logMessage("Visibility unknown (insufficient station coverage, %.2f%%)",
               readings.observations.coverage * 100);
    return;
  }

  const auto &observation = readings.observations.primary;
  tm local;
  char observed[32];
  localtime_r(&observation.timestamp, &local);
  strftime(observed, sizeof(observed), "%Y-%m-%d %H:%M %Z", &local);

  char summary[160];
  snprintf(summary, sizeof(summary),
           "------------------------\n"
           "Observed        %s\n"
           "Primary         FMI %s\n"
           "Primary level   %s  |  R-index %.2f",
           observed, observation.station->code, observation.activity(),
           observation.index);
  char north[80]{};
  const auto &warning = readings.observations.north;
  if (warning.station)
    snprintf(north, sizeof(north),
             "North           FMI %s  |  %s  |  R-index %.2f\n",
             warning.station->code, warning.activity(), warning.index);
  if (readings.status != Readings::Status::Ready) {
    logMessage("%s\n%sVisibility      unknown (no fresh weather)", summary,
               north);
    return;
  }

  char trend[64]{};
  if (std::isfinite(observation.trend))
    snprintf(trend, sizeof(trend), "R change        %+.1f over 30 min\n",
             observation.trend);

  const auto &view = readings.view;
  logMessage("%s\n%s%s"
             "Clouds          %d%%  (Open-Meteo)\n"
             "Sun             %.1f° elevation\n"
             "Moon            %.1f° elevation  |  %.0f%% lit\n"
             "Area activity   %.1f\n"
             "Coverage        %.1f/100\n"
             "Sky score       %.1f\n"
             "Visibility      %s  (%.1f/100)",
             summary, trend, north, readings.clouds.total, readings.sun,
             readings.moon.elevation, readings.moon.illumination * 100,
             readings.observations.activity,
             readings.observations.coverage * 100, view.conditions,
             view.recommendation(), view.score);
}

void monitorAurora() {
  static unsigned long lastAttempt = 0;
  static unsigned long interval = 0;
  if (!WiFi.isConnected() || millis() - lastAttempt < interval ||
      !esp32common::clockReady())
    return;
  lastAttempt = millis();

  const Readings readings = getReadings();
  printReadings(readings);
  interval = readings.status == Readings::Status::Ready ||
                     readings.status == Readings::Status::InsufficientCoverage
                 ? 5 * 60000
                 : 60000;
}

void printPortalAddress() {
  logMessage("Setup hotspot open. Join %s and open http://%s/", portalSsid,
             portal.address().toString().c_str());
}

} // namespace

void setup() {
  Serial.begin(115200);
  pinMode(setupButtonPin, INPUT_PULLUP);
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, HIGH);
  delay(2000);

  // A warm reset can retain the clock before Wi-Fi reconnects.
  esp32common::startNtp(aurora::finnishTimeZone);
  esp32common::printDeviceInfo();

  logMessage("Starting Wi-Fi");
  setupReady = preferences.begin("aurora-settings") &&
               portal.begin(portalSsid, portalPassword);
  if (!setupReady) {
    logMessage("Could not start the configuration portal.");
    return;
  }
  if (portal.isOpen()) {
    printPortalAddress();
  }
}

void loop() {
  const bool wasOpen = portal.isOpen();
  portal.handleClient();
  if (wasOpen && !portal.isOpen())
    logMessage("Setup hotspot closed.");
  digitalWrite(LED_BUILTIN, WiFi.isConnected() ? LOW : HIGH);
  if (setupReady && esp32common::setupButtonPressed()) {
    if (portal.isOpen()) {
      portal.end();
      logMessage("Setup hotspot closed.");
    } else if (portal.open(portalSsid, portalPassword)) {
      printPortalAddress();
    } else {
      logMessage("Could not start the configuration portal.");
    }
  }
  if (setupReady && !portal.isOpen())
    monitorAurora();
  delay(2);
}

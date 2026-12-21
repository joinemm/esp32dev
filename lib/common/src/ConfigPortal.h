#pragma once

#include <Preferences.h>
#include <WiFiManager.h>

namespace esp32common {

class ConfigPortal {
public:
  enum class Type { Text, Number };

  struct Field {
    Field(const char *key, const char *label, Type type = Type::Text,
          unsigned maxLength = 128);

    WiFiManagerParameter parameter;
    Type type;
    unsigned maxLength;
  };

  struct SubmittedValue {
    String text;
    double number = 0;
  };
  // Values follow field order. Return an error message or nullptr to accept.
  using Validator = const char *(*)(const SubmittedValue *);

  // Open the Preferences namespace for writing before calling begin().
  ConfigPortal(Preferences &preferences, Field *fields, size_t fieldCount,
               Validator validate = nullptr);

  void onSave(void (*callback)()) { manager_.setSaveParamsCallback(callback); }
  bool begin(const char *ssid, const char *password);
  bool open(const char *ssid, const char *password);
  bool isOpen();
  void handleClient();
  void end();
  IPAddress address() const;

private:
  // WiFiManager 2.0.17 has no public setter for its Back button.
  struct PortalManager : WiFiManager {
    PortalManager() { _showBack = true; }
  };

  bool configureServer();
  void loadParameters();
  bool saveParameters(WebServer &server);

  Preferences &preferences_;
  Field *fields_;
  size_t fieldCount_;
  Validator validate_;
  PortalManager manager_;
};

} // namespace esp32common

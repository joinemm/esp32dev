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

  // Open the Preferences namespace for writing before calling begin().
  ConfigPortal(Preferences &preferences, Field *fields, size_t fieldCount);

  bool begin(const char *ssid, const char *password);
  bool open(const char *ssid, const char *password);
  bool isOpen();
  void handleClient();
  void end();
  IPAddress address() const;

private:
  bool configureServer();
  void loadParameters();
  bool saveParameters(WebServer &server);

  Preferences &preferences_;
  Field *fields_;
  size_t fieldCount_;
  WiFiManager manager_;
};

} // namespace esp32common

#include "ConfigPortal.h"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace esp32common {
namespace {

String escapeHtml(String text) {
  text.replace("&", "&amp;");
  text.replace("<", "&lt;");
  text.replace(">", "&gt;");
  text.replace("'", "&#39;");
  text.replace("{", "&#123;");
  return text;
}

} // namespace

ConfigPortal::ConfigPortal(Preferences &preferences, Field *fields,
                           size_t fieldCount, Validator validate)
    : preferences_(preferences), fields_(fields), fieldCount_(fieldCount),
      validate_(validate) {}

ConfigPortal::Field::Field(const char *key, const char *label, Type type,
                           unsigned maxLength)
    : parameter(key, label, "", maxLength), type(type), maxLength(maxLength) {}

bool ConfigPortal::begin(const char *ssid, const char *password) {
  for (size_t i = manager_.getParametersCount(); i < fieldCount_; ++i) {
    auto &parameter = fields_[i].parameter;
    const char *key = parameter.getID();
    if (!key || !*key || std::strlen(key) > 15 ||
        !manager_.addParameter(&parameter)) {
      return false;
    }
  }

  WiFi.mode(WIFI_STA);
  manager_.setConfigPortalBlocking(false);
  manager_.setConnectTimeout(8);
  manager_.setCleanConnect(true);
  manager_.setDebugOutput(false);
  manager_.setDisableConfigPortal(false);
  manager_.setAPClientCheck(true);
  manager_.setConfigPortalTimeout(30);
  const char *menu[] = {"wifi", "param"};
  manager_.setMenu(menu, 2);

  if (manager_.autoConnect(ssid, password)) {
    return true;
  }
  return configureServer();
}

bool ConfigPortal::open(const char *ssid, const char *password) {
  if (isOpen()) {
    return true;
  }
  manager_.startConfigPortal(ssid, password);
  return configureServer();
}

bool ConfigPortal::isOpen() { return manager_.getConfigPortalActive(); }

bool ConfigPortal::configureServer() {
  if (!isOpen()) {
    return false;
  }

  auto &server = *manager_.server;
  for (const char *route :
       {"/info", "/erase", "/restart", "/exit", "/close", "/update"}) {
    server.removeRoute(route);
  }
  server.removeRoute("/u", HTTP_POST);

  const char *headers[] = {"Origin", "Referer"};
  server.collectHeaders(headers, 2);
  server.addMiddleware([this](WebServer &request, Middleware::Callback next) {
    const IPAddress ap = WiFi.softAPIP();
    const String path = request.uri();
    const bool savingParams = path == "/paramsave";
    const bool savingWiFi = path == "/wifisave";
    const String host = ap.toString();
    const String origin = "http://" + host;
    if (request.client().localIP() != ap) {
      request.send(403);
      return false;
    }
    if (savingParams || savingWiFi) {
      const String source = request.header("Origin");
      const bool sameOrigin =
          source == origin ||
          (source.isEmpty() &&
           request.header("Referer").startsWith(origin + "/"));
      if (request.method() != HTTP_POST || request.hostHeader() != host ||
          !sameOrigin) {
        request.send(403);
        return false;
      }
      if (savingWiFi) {
        request.sendHeader("Refresh", "12; url=/");
      }
    }
    request.sendHeader("Cache-Control", "no-store");
    if (path == "/param") {
      if (request.hostHeader() != host) {
        request.send(403);
        return false;
      }
      loadParameters();
    }
    return (!savingParams || saveParameters(request)) && next();
  });
  return true;
}

void ConfigPortal::handleClient() { manager_.process(); }

void ConfigPortal::end() {
  if (isOpen()) {
    manager_.stopConfigPortal();
  }
}

IPAddress ConfigPortal::address() const { return WiFi.softAPIP(); }

void ConfigPortal::loadParameters() {
  for (size_t i = 0; i < fieldCount_; ++i) {
    Field &field = fields_[i];
    const char *key = field.parameter.getID();
    const auto storedType = preferences_.getType(key);
    String value;
    if (field.type == Type::Number && storedType == PT_BLOB) {
      const double number = preferences_.getDouble(key, NAN);
      if (std::isfinite(number)) {
        char formatted[32];
        snprintf(formatted, sizeof(formatted), "%.17g", number);
        value = formatted;
      }
    } else if (field.type == Type::Text && storedType == PT_STR) {
      value = escapeHtml(preferences_.getString(key));
    }
    field.parameter.setValue(
        value.c_str(), std::max<unsigned>(field.maxLength, value.length()));
  }
}

bool ConfigPortal::saveParameters(WebServer &server) {
  std::vector<SubmittedValue> values(fieldCount_);

  for (size_t i = 0; i < fieldCount_; ++i) {
    const Field &field = fields_[i];
    const char *key = field.parameter.getID();
    const char *label = field.parameter.getLabel();
    auto &value = values[i];
    value.text = server.arg(key);
    if (!server.hasArg(key) || value.text.length() > field.maxLength ||
        std::strlen(value.text.c_str()) != value.text.length()) {
      server.send(400, "text/plain",
                  String("Invalid value for ") + label + ".");
      return false;
    }
    if (field.type == Type::Number && !value.text.isEmpty()) {
      char *end;
      errno = 0;
      value.number = std::strtod(value.text.c_str(), &end);
      if (end == value.text.c_str() || *end != '\0' || errno == ERANGE ||
          !std::isfinite(value.number)) {
        server.send(400, "text/plain",
                    String("Enter a valid number for ") + label + ".");
        return false;
      }
    }
  }

  if (validate_) {
    if (const char *error = validate_(values.data())) {
      server.send(400, "text/plain", error);
      return false;
    }
  }

  for (size_t i = 0; i < fieldCount_; ++i) {
    const Field &field = fields_[i];
    const char *key = field.parameter.getID();
    const auto &value = values[i];
    bool saved;
    if (value.text.isEmpty()) {
      saved = !preferences_.isKey(key) || preferences_.remove(key);
    } else if (field.type == Type::Number) {
      saved = preferences_.putDouble(key, value.number) == sizeof(value.number);
    } else {
      saved = preferences_.putString(key, value.text.c_str()) ==
              value.text.length();
    }
    if (!saved) {
      server.send(500, "text/plain",
                  "Could not save settings. Please try again.");
      return false;
    }
  }
  return true;
}

} // namespace esp32common

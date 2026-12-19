#include <Arduino.h>
#include <Common.hpp>

void setup() {
  Serial.begin(115200);
  delay(2000);

  esp32common::printDeviceInfo();
}

void loop() {}

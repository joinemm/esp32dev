#include <Arduino.h>
#include <DFRobot_LedDisplayModule.h>
#include <Wire.h>

namespace {
constexpr double samplePrice = 13.25;
DFRobot_LedDisplayModule display(&Wire, 0x48);
} // namespace

void setup() {
  Serial.begin(115200);
  while (display.begin(display.e4Bit) != 0) {
    Serial.println("Display unavailable. Check power and I2C wiring.");
    delay(1000);
  }
  display.setDisplayArea(1, 2, 3, 4);
  display.print(samplePrice);
  Serial.printf("Sample price: %.2f\n", samplePrice);
}

void loop() { delay(1000); }

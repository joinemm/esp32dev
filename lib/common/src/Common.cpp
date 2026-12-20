#include "Common.h"

#include <Arduino.h>

namespace esp32common {

void printDeviceInfo() {
  Serial.printf("Chip: %s (revision %u)\n", ESP.getChipModel(),
                static_cast<unsigned>(ESP.getChipRevision()));
  Serial.printf("CPU: %u cores at %u MHz\n",
                static_cast<unsigned>(ESP.getChipCores()),
                static_cast<unsigned>(ESP.getCpuFreqMHz()));
  Serial.printf("Flash: %u bytes\n", static_cast<unsigned>(ESP.getFlashChipSize()));
}

}

# Energy Price Display

The XIAO ESP32-S3 shows **13.25** on a DFRobot DFR0645-R at startup. Change
`samplePrice` in [src/main.cpp](src/main.cpp) to try another positive four-digit
value. The firmware does not fetch live prices.

## Wiring

The [DFRobot driver](https://github.com/DFRobot/DFRobot_LedDisplayModule) uses
the board's default I2C pins and the four-digit module address `0x48`.

| XIAO ESP32-S3 | Adafruit 757 | DFR0645-R |
| ------------- | ------------ | --------- |
| 5V            | HV           | VCC       |
| 3V3           | LV           | —         |
| GND           | GND          | GND       |
| D4 (GPIO5)    | A1 → B1      | SDA       |
| D5 (GPIO6)    | A2 → B2      | SCL       |

Follow the
[build and upload instructions](../../README.md#test-and-flash-a-project) using
`energy-price-display`. If initialization fails, the firmware logs an error at
115200 baud and retries once per second.

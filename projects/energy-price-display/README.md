# Energy Price Display

The XIAO ESP32-S3 displays the current Finnish electricity price in c/kWh on a
DFRobot DFR0645-R. It adds the retailer margin to the VAT-inclusive
[Pörssisähkö.net v2 price](https://porssisahko.net/api) every quarter hour.
Negative prices include a minus sign. The display shows `----` while waiting for
NTP or a valid price.

## Setup

When Wi-Fi setup is needed, join **Energy Price Setup** with password
`energy-setup` and open <http://192.168.4.1/>. Press BOOT to reopen or close the
hotspot. Press **Save** to apply settings immediately. The display changes
brightness while the hotspot stays open. Blank fields restore the defaults.

| Setting             | Values                          | Default |
| ------------------- | ------------------------------- | ------- |
| Retailer margin     | VAT-inclusive c/kWh, e.g. 0.45  | 0       |
| Forecast hours      | 12, 24 or 48                    | 48      |
| Display brightness  | Whole numbers from 1 to 8       | 8       |
| Color scale ceiling | Positive c/kWh including margin | 30      |

## Forecast and cache

Serial output at 115200 baud shows 48 intervals starting at the current quarter
hour in UTC. The 12, 24 and 48 hour settings average one, two and four quarters
per interval respectively. An incomplete interval prints `----`. The API returns
the latest published prices, so the full future window is usually unavailable.

Each serial row includes an LED color in `#RRGGBB` format. Colors use the
interval average including VAT and retailer margin. The default gradient matches
the [Pörssisähkö.net chart](https://porssisahko.net/). It runs from green at 0
c/kWh through yellow at 10, orange at 15 and red near 20 to magenta at 30 and
above. Negative prices continue along the site's hue scale. Changing the ceiling
rescales the gradient proportionally. Missing prices leave the LED off
(`#000000`).

Prices remain in RAM through Wi-Fi outages. The device downloads prices after
NTP sync and checks for tomorrow's prices when 11 hours of coverage remain
(normally around 14:00 Finnish time). It retries after 30 minutes if publication
is delayed or after five minutes when the current price is missing. A restart
requires Wi-Fi to synchronize time and refill the cache.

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

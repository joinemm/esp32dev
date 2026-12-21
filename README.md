# ESP32 firmware

## Projects

- [Aurora Lamp](projects/aurora-lamp/) combines geomagnetic activity, cloud
  cover and local sky brightness to estimate when to look for northern lights.
- [Energy Price Display](projects/energy-price-display/) shows the current
  Finnish electricity price on a four-digit seven-segment display.

## Libraries

- [Common](lib/common/) provides reusable components for ESP32 firmware
  projects.

## Test and flash a project

Run `nix develop` from the repository root. These examples use Aurora Lamp. For
another project, replace `aurora-lamp` with its directory name.

For projects with a native environment, run the project's native tests on your
computer without a connected board.

```sh
pio test -d projects/aurora-lamp -e native
```

To flash the firmware, connect the board and run `pio device list`. Replace
`/dev/ttyACM0` with the port listed for your board, then build, upload and open
the serial monitor.

```sh
pio run -d projects/aurora-lamp -t upload --upload-port /dev/ttyACM0
pio device monitor -p /dev/ttyACM0 -b 115200
```

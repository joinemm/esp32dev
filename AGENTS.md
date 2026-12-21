# ESP32 firmware

## Working preferences

- Check upstream examples first. Start with stock behavior and SDK defaults. Add
  code only for gaps the device actually needs.
- Keep APIs small. Use libraries directly when a wrapper would just forward
  calls. When asked to simplify, remove redundant code and fields.
- Make setup outcomes visible to the user.
- Explain failures in plain language and give the exact command to reproduce or
  verify the fix.

## Project conventions

- Describe libraries by purpose in the top-level README. Keep function lists out
  of the overview.

- Put reusable code in `lib/common/src` and device-specific behavior in
  `projects/<name>/src`. Keep common independent of its callers. Use `.h` for
  C++ headers.
- Share PlatformIO settings through `common.ini`. Declare common library
  dependencies in `lib/common/library.json`, including framework libraries used
  by public headers. The library has its own `platformio.ini` and clangd
  database. A dependency declared only by a device can leave common headers
  broken in the editor even when the firmware builds.
- Use WiFiManager’s stock pages and credential storage. Let the caller define
  extra fields and store them directly with Preferences.
- Keep the main loop responsive so the portal and setup button work during
  normal operation. Use UTC and keep the ESP32’s built-in NTP sync in the shared
  Ntp module.
- Wait for the NTP callback before starting HTTPS. Reuse `esp32common::getHttps`
  with the service's trusted CA. Parse JSON from `HttpsBody` inside the
  callback. Its timed reads handle pauses between TLS packets that caused empty
  responses on the ESP32-S3.

## Verification

Run `nix develop` from the repo root. Start the editor from that environment so
clangd inherits `CLANGD_FLAGS` and can query the ESP32 toolchain.

- Use `nix fmt -- <changed-files>` from the repo root to format files you
  edited. Run `nix fmt` for repository-wide formatting.
- Build affected firmware with `pio run -d projects/<name>`.
- Run `compile-commands` after source layout or dependency changes to refresh
  clangd databases. Check affected headers directly, for example
  `clangd --check=lib/common/src/Clouds.h --check-locations=false`.
- For hardware testing, identify the board with `pio device list`. Flash with
  `pio run -d projects/<name> -t upload --upload-port <port>` and monitor with
  `pio device monitor -p <port> -b 115200`.
- Report which behaviors you verified on hardware and which checks ran locally.
- When I correct you, and it's something you might do wrong again, include the
  correction in AGENTS.md

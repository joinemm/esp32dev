# Aurora Lamp

- Use GitHub math fences for displayed equations in the README. Use
  `\text{clamp}` because GitHub blocks `\operatorname`.
- In `src/main.cpp`, `monitorAurora()` schedules one `getReadings()` call per
  refresh. Pass the resulting `const Readings &` to `printReadings()` and any
  future LED consumer. Keep fetching, scoring and history updates out of output
  code.
- Check `Readings::Status` before using the result. Only `Ready` has a valid
  `view`. Use `view.alert` for the alert decision, including hysteresis.
  `NoWeather` still has a valid FMI observation. Treat unavailable visibility as
  unknown and avoid keeping a stale alert active.
- Keep station selection, FMI parsing and station thresholds in `Aurora.h`. Keep
  trend, viewing scores and hysteresis in `Viewing.h`. Scores are heuristic
  points out of 100.
- Show the 0–100 visibility scale in both portal labels. Start strictly above
  the start threshold and clear strictly below the clear threshold.
- Keep the device timezone set to `aurora::finnishTimeZone`. FMI chart decoding
  and local log timestamps depend on it. Use UTC for freshness and astronomy.
- Read `latitude` and `longitude` as doubles from Preferences namespace
  `aurora-settings`. Preserve saved settings across flashes. Invalidate cached
  weather and monitor history when the location changes.

## Verification

- Build from the repository root with `pio run -d projects/aurora-lamp`.
- When changing scoring, alert history or FMI timestamps, run
  `pio test -d projects/aurora-lamp -e native`. Use PlatformIO and Unity for
  host tests so PlatformIO manages dependencies and compilation.
- After flashing, verify NTP synchronization and a fresh station reading with
  weather and visibility on the serial console.

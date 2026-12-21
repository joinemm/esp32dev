# Aurora Lamp

**Is it worth stepping outside to look for auroras now?** The lamp combines two
estimates. **Area activity** $A$ measures the strength of the magnetic
disturbance around the observer. **Sky quality** $S$ measures how much darkness,
cloud cover and moonlight favor seeing a display.

Both scores range from 0 to 100. Geographic coverage $C$ scales their combined
**visibility score** $V$.

```math
V = \frac{A S}{100}\sqrt{C}
```

<br>

For example, at full coverage, activity of 80 under a sky rated 75 gives a
visibility score of 60. Daylight or complete low cloud reduces it to zero.

This two-stage approach follows [Ge and Zhang (2026), _Aurora Hunter_][hunter].
The lamp uses explicit scoring rules in place of the paper's trained models.
**The scores are points, not probabilities.** The alert decision also depends on
how well nearby stations cover the location and whether an alert is already
active.

## Worked example — Rovaniemi

Consider an observer at 66.503° N, 25.73° E. Suppose three stations have fresh
readings. The following values are illustrative. Each station has its own yellow
and red thresholds, so the model puts the readings on a common scale before
combining them.

| Station   | Yellow / red | R now | Change in 30 min | Activity points | Geographic weight |
| --------- | -----------: | ----: | ---------------: | --------------: | ----------------: |
| Pello     |     73 / 285 |   285 |                0 |              80 |             0.849 |
| Ranua     |     70 / 240 |   155 |              +48 |              61 |             0.789 |
| Sodankylä |     74 / 290 |   435 |                0 |             100 |             0.616 |

Ranua is closest by straight-line distance. **Pello is the primary station**
because its latitude is closer to the observer's. Sodankylä supplies the
strongest northern advisory. All three contribute to the local estimate.

```math
A = \frac{0.849 \cdot 80 + 0.789 \cdot 61 + 0.616 \cdot 100}
         {0.849 + 0.789 + 0.616}
  \approx 78.8
```

<br>

```math
C = 1 - (1 - 0.849)(1 - 0.789)(1 - 0.616) \approx 0.988
```

<br>

With the default thresholds and geographic coverage $C$ of about 98.8%, an alert
starts above 70 points if Pello is red and stays active down to 55 points.
Suppose the Sun is 20° below the horizon, the Moon has set and only low clouds
are present.

| Low cloud | Sky quality | Visibility | Previously off | Previously on  |
| --------: | ----------: | ---------: | -------------- | -------------- |
|        0% |         100 |       78.3 | Go outside now | Go outside now |
|       50% |          75 |       58.7 | Likely         | Go outside now |
|       80% |          36 |       28.2 | Possible       | Possible       |
|      100% |           0 |          0 | Unlikely       | Unlikely       |

The second row illustrates **hysteresis**. If clouds briefly obscure part of a
display, the lamp keeps the alert active. Starting a new alert requires stronger
evidence.

## 1. How active is each station?

The Finnish Meteorological Institute (FMI) publishes a local [R-index][fmi]
every five minutes. It measures changes in the three components of Earth's
magnetic field over ten minutes. Changes in the latest five minutes carry twice
the weight of changes in the preceding five.

For each station, take the newest valid [FMI reading][feed] no more than 20
minutes old. Let **R** be that reading, **Y** the station's yellow threshold and
**H** its red threshold. [FMI's thresholds][chart] reflect how magnetic
disturbances relate to weak and strong auroras at different locations. For
example, R = 120 is high at Nurmijärvi and moderate at Ranua.

The base score **B** interpolates between four points. Zero activity gives 0
points, yellow gives 40, red gives 80, and 1.5 times red gives 100.

| Range        | Level    | Base score B             |
| ------------ | -------- | ------------------------ |
| 0 ≤ R < Y    | Low      | 40R / Y                  |
| Y ≤ R < H    | Moderate | 40 + 40(R − Y) / (H − Y) |
| H ≤ R < 1.5H | High     | 80 + 40(R / H − 1)       |
| R ≥ 1.5H     | High     | 100                      |

### Trend adjustment

The model gives a rising disturbance a small boost and a fading one a small
penalty. Throughout this document, clamp(x, a, b) limits x to the interval from
a to b.

```math
\begin{aligned}
\Delta R &= R(t) - R(t - 30\,\text{min}) \\[0.5em]
T &= \text{clamp}\left(\frac{5\,\Delta R}{H}, -5, 5\right) \\[0.5em]
a &= \text{clamp}(B + T, 0, 100)
\end{aligned}
```

<br>

Here **t** is the station's latest observation time and **a** is its adjusted
activity. If any of the seven five-minute samples is missing, T = 0. The raw R
value still determines the station's level.

In the example, Ranua's R of 155 is halfway between 70 and 240, giving 60
points. Its rise of 48 adds 5 × 48 / 240 = 1 point.

## 2. How representative is each station?

Auroral displays often extend farther east–west than north–south.
[FMI recommends prioritizing stations at a similar latitude][fmi]. The lamp
models this with an elliptical Gaussian. The weight falls smoothly with
distance, twice as quickly north–south as east–west.

Let φ and λ be the observer's geographic latitude and longitude in radians. For
station i, use [coordinates][image] φᵢ and λᵢ. Wrap the longitude difference to
the interval from −π to π. A local planar approximation gives northward and
eastward offsets in kilometres.

```math
\begin{aligned}
N_i &= 6371(\varphi_i - \varphi) \\[0.5em]
E_i &= 6371(\lambda_i - \lambda)\cos\left(\frac{\varphi_i + \varphi}{2}\right)
\end{aligned}
```

<br>

```math
w_i = \exp\left[-\frac{1}{2}\left(
\left(\frac{N_i}{100}\right)^2 + \left(\frac{E_i}{200}\right)^2
\right)\right]
```

<br>

For example, 100 km north and 200 km east each give a weight of about 0.61 when
the other offset is zero. There is no fixed distance cutoff. The **primary
station** is the fresh station with the largest weight.

[Van de Kamp et al. (2026)][brightness] compared calibrated camera images at
Kilpisjärvi with local R and suggested that a magnetometer within roughly 100 km
can be a useful proxy for auroral brightness. This motivated the north–south
scale. The Gaussian shape and 2:1 ratio are design choices.

### Area activity and coverage

Sum over all stations with fresh readings. Each station contributes its adjusted
activity aᵢ in proportion to its weight wᵢ.

```math
A = \frac{\sum_i w_i a_i}{\sum_i w_i}
\qquad C = 1 - \prod_i (1 - w_i)
```

<br>

**A** is the weighted mean. **C** measures geographic coverage from 0 to 1. The
second equation multiplies the uncovered fractions left by each station. The
lamp displays 100C as coverage points.

The distinction matters during outages. If only one station remains, its
activity becomes the entire weighted mean whether its weight is 0.9 or 0.2. Its
coverage is 90 or 20 points respectively. Lower coverage reduces the visibility
score without changing the estimated activity.

### Northern advisory

A display to the north may be visible near the horizon or move south. Following
[FMI's guidance][fmi], the lamp considers fresh stations north of the observer
that have reached at least yellow, excluding the primary.

```math
\text{Northern signal}_i = B_i w_i \frac{N_i}{\sqrt{N_i^2 + E_i^2}}
```

<br>

The last factor is the cosine of the bearing from north. It equals one due north
and approaches zero toward east or west. The lamp reports the strongest signal
if it reaches 20 points. It uses the base score Bᵢ before the trend adjustment.
The station already contributes to A, so the advisory adds no extra points and
carries no guaranteed lead time.

## 3. How much does the sky allow us to see?

The sky score combines three factors at the observer's location. Each factor can
reduce visibility independently.

### Darkness

For solar elevation h in degrees, negative below the horizon,

```math
D = \text{clamp}\left(\frac{-h - 6}{12}, 0, 1\right)
```

<br>

The model gives no credit for darkness at −6° or higher, half credit at −12°,
and full credit at −18° or lower.

### Cloud cover

Let total, low, mid and high be [Open-Meteo cloud cover][weather] percentages
from 0 to 100. The model uses the largest weighted cover fraction to avoid
adding overlapping layers.

```math
F = \frac{\max(0.5\,\text{total},\, \text{low},\, 0.9\,\text{mid},\, 0.7\,\text{high})}{100}
```

<br>

The cloud transmission factor is $1 - F^2$. This quadratic penalty leaves room
for viewing through gaps. A sky with 50% low cloud retains 75% of the score. At
100% low cloud the score falls to zero. A completely overcast high layer alone
retains 51%. This is why the total cloud percentage alone cannot explain the sky
score.

### Moonlight

Let f be the illuminated fraction of the Moon from 0 to 1 and m its elevation in
radians. A Moon below the horizon contributes no penalty. A full Moon directly
overhead reduces the score by 25%.

```math
\begin{aligned}
M &= f \max(0, \sin m) \\[0.5em]
S &= 100 D (1 - F^2)(1 - 0.25 M)
\end{aligned}
```

<br>

The lamp estimates the Sun's elevation using NOAA's fractional-year equations
and the Moon's position and illumination using low-order orbital terms based on
[SunCalc][suncalc].

## 4. When does the lamp recommend going outside?

The square root of coverage discounts every recommendation. At 25% coverage, the
visibility score is halved. Even perfect conditions can only reach 50 points.
Below 6.25% coverage, the maximum falls below the 25 points needed for
“possible”, so the lamp reports **insufficient coverage** and leaves visibility
unknown. This rule uses fresh station readings regardless of national borders.

- **Start alert above** a visibility score of 70 by default, provided the
  primary station is red.
- **Clear alert below** a visibility score of 55 by default.
- A score exactly at the start threshold cannot start an alert. A score exactly
  at the clear threshold keeps an active alert on.

| First matching condition | Recommendation |
| ------------------------ | -------------- |
| Alert active             | Go outside now |
| V ≥ 50                   | Likely         |
| V ≥ 25                   | Possible       |
| V < 25                   | Unlikely       |

Missing data produces **unknown** visibility and no current alert. A successful
reading can resume the previous alert if the primary station and location are
unchanged and the observation timestamps are at most ten minutes apart. This
allows one missed sample. A backward clock jump or more than ten minutes between
successful evaluations (plus 30 seconds for network delays) also resets alert
history.

During the repeated hour when Finnish summer time ends, the lamp requires a
second occurrence of a repeated FMI timestamp. A single row could be an hour
old. If FMI merges the two occurrences, the lamp cannot use that sample.

## Research and limits

- Ge and Zhang (2026),
  [_Aurora Hunter: A Two-Stage Framework for
  Probabilistic Visibility Forecasting_][hunter], sections IV and VI. The paper
  motivates separating aurora occurrence from observing conditions. Its reported
  accuracy applies to the authors’ trained models.
- Van de Kamp et al. (2026),
  [_Statistical analysis of auroral brightness
  and geomagnetic disturbances as described by the local R index_][brightness],
  _Journal of Space Weather and Space Climate_ 16, 34. This study connects local
  R to optical brightness and discusses the influence of light pollution.
- Dimitrakoudis et al. (2022),
  [_Sensitivity of Ground Magnetometer Array
  Elements for GIC Applications I_][bear], and Gottesman et al. (2024),
  [_Identifying Ionospheric Small-Scale Currents_][pairs]. Both studies examine
  spatial variation in magnetic disturbances. Neither establishes a distance law
  for naked-eye aurora visibility.

The lamp estimates present conditions. Its point scales, trend adjustment,
geographic weights, coverage formula, sky penalties and alert thresholds remain
uncalibrated. A clear view of the northern horizon and low local light pollution
can make a substantial difference at the same score.

## Running the lamp

From the repository root, enter the Nix development shell and use PlatformIO.
Replace `<port>` with the device shown by `pio device list`.

```sh
nix develop
pio run -d projects/aurora-lamp
pio device list
pio run -d projects/aurora-lamp -t upload --upload-port <port>
pio device monitor -p <port> -b 115200
```

On first setup, join **Aurora Lamp Setup** with password `aurora-setup` and open
the address printed on serial. Configure Wi-Fi and enter the observer's latitude
and longitude in decimal degrees. North and east are positive. For central
Rovaniemi, use `66.503` and `25.73`. The setup button on GPIO 0 toggles the
portal. Monitoring pauses while the portal is open.

Set **Start alert above** and **Clear alert below** alongside the coordinates.
Both use visibility scores from 0 to 100. The clear threshold cannot exceed the
start threshold. Setting Start to 100 disables new alerts. Setting Clear to 0
prevents the score alone from clearing an alert, even in daylight. Clear either
field to restore its default. The lamp saves these settings in Preferences under
`aurora-settings` and applies changes at the next successful refresh, starting
with a fresh alert decision.

The [monitor](src/main.cpp) refreshes every five minutes and retries missing FMI
or weather data after one minute. Logs show Finnish local time. The
[station table and geographic weights](src/Aurora.h) feed the
[scoring model](src/Viewing.h), which uses the shared
[solar](../../lib/common/src/Solar.h) and [lunar](../../lib/common/src/Moon.h)
calculations.

[feed]: https://cdn.fmi.fi/apps/magnetic-disturbance-observation-graphs/serve-data.php
[chart]: https://cdn.fmi.fi/apps/magnetic-disturbance-observation-graphs/index.php?embed=1&lang=fi&magDistObsStationParamName=station
[fmi]: https://space.fmi.fi/image/realtime/SSA/r-index/information/
[image]: https://space.fmi.fi/image/www/index.php?page=stations
[weather]: https://open-meteo.com/en/docs
[suncalc]: https://github.com/mourner/suncalc/blob/v1.9.0/suncalc.js
[hunter]: https://arxiv.org/html/2605.24038v2
[brightness]: https://doi.org/10.1051/swsc/2026026
[bear]: https://doi.org/10.1029/2021SW002919
[pairs]: https://doi.org/10.1029/2024JA032936

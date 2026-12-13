# Power

How much battery Keepsake uses, and how to measure it (#5).

## The power log

Keepsake appends a row to `.keepsake/power.csv` on the SD card:

- at start-up (`boot`) and before a shutdown (`shutdown`);
- right before light sleep (`light_sleep`) and after waking from it (`wake`, with what woke it);
- every 15 minutes while awake or resting (`timer`).

It moves to `power-old.csv` past 512 KB (weeks of rows). Each write is one short append, so the
log costs next to nothing.

| Column | Meaning |
|---|---|
| `unix_time` | the clock (seconds since 1970; small numbers mean the clock wasn't set) |
| `uptime_s` | seconds since start-up |
| `event` | `boot`, `timer`, `light_sleep`, `wake`, `shutdown` |
| `battery_mv`, `battery_pct` | from the AXP2101 |
| `usb`, `charging` | 1 or 0 |
| `awake_s`, `display_sleep_s`, `light_sleep_s` | time spent in each stage since start-up |
| `detail` | the wake cause on `wake` rows |

Nothing is written during light sleep itself (or by the clock lock screen's quick repaints, or an
automatic switch-off from light sleep), so a night shows as a `light_sleep` row in the evening
and a `wake` row (or a `boot` row, after an automatic switch-off) in the morning.

## Reading a night

Take the `light_sleep` row and the next `wake` row, unplugged (`usb` 0):

    drain (mA) ≈ (pct_before - pct_after) / 100 × 1500 mAh / hours asleep

The battery percentage is the AXP2101's estimate and is least accurate near empty; the voltage
drop is a useful cross-check (a 1-cell Li-ion goes from about 4.1 V full to about 3.5 V near
empty).

## Baseline

| Stage | Drain | Measured |
|---|---|---|
| Light sleep, voice notes off, codec off (1.40.0+) | to be measured | |
| Display resting (screen asleep, processor awake) | to be measured | |
| Awake, reading | to be measured | |
| Before 1.40.0, light sleep | about 20 mA (25% → 11% in ~10 h) | 2026-12-13 |
| Before 1.38.2, setup hotspot stuck on | about 170 mA (91% → 13% in 7 h) | 2026-12-12 |

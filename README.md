# Keepsake

![Keepsake](assets/logos/keepsake-logo.png)

Keepsake is cozy firmware for the [Waveshare ESP32-S3-ePaper-3.97](https://docs.waveshare.com/ESP32-S3-ePaper-3.97):
a calm e-paper **book reader** first, an **ambient companion** (clock, calendar, weather, indoor climate) second, with
photos and voice notes alongside. It's designed as a gift for someone who reads a lot and doesn't want to
think about the tech: setup and recovery need no AI or API knowledge, battery life matters, and it should feel warm
rather than gadgety.

Keepsake is a fork of [Chroninkle](https://github.com/mach1na/chroninkle) (a voice-first thought-capture app), which
grew out of ALXV Labs' Followup. Chroninkle's tagged voice notes are still here, off by default.

**Status:** working day to day, in final testing before its first release. Work and ideas are tracked as
[issues](https://github.com/ekhumbata/keepsake/issues); the plan of record is [`docs/plan.md`](docs/plan.md).

## What it does

- **Books:** DRM-free EPUB and `.txt` from the SD card, in a proper reading font at three sizes, with contents,
  bookmarks, covers and saved places. Home opens on **Continue reading**: one press and you're back on your page.
- **Photos:** full screen, straight from a phone or camera, with captions and dates. One of them is the lock screen.
- **Lock screen:** a photo, the date, or a clock with the weather, indoor temperature and humidity, and the month.
- **Special days:** birthdays, anniversaries, holidays and your own days get a greeting and a card, in your own words.
- **Voice notes:** press to record, press to stop, play it back.
- **Two companions:** Bookworm looks after the books, Mochi keeps you company.
- **Made to be given:** one [setup file](docs/creator-manual.md#the-setup-file) on the SD card sets up Wi-Fi, names,
  dates and messages, then deletes itself. The introduction and welcome note wait for the person it's for. Without
  the file, Wi-Fi is set up from a phone.
- **Easy on the battery:** it rests, locks and sleeps by itself, turns Wi-Fi off while asleep, and switches off after
  two hours alone on battery.
- **Updates over Wi-Fi** from GitHub Releases, going back to the old version if a new one doesn't start properly.
- **USB drive mode** to copy books and photos from a computer.
- **Optional:** with a Gemini API key, voice notes are transcribed. Everything else works without one.

## Documentation

| Document | For |
| --- | --- |
| [User manual](docs/user-manual.md) | using a Keepsake: every screen and button |
| [Printable guide](docs/print/keepsake-guide.pdf) | a short paper guide to give with one |
| [Creator's manual](docs/creator-manual.md) | building one, setting it up, giving it away, updates, troubleshooting |
| [Guide](docs/guide.md) | the feature list with status, and short how-tos |
| [CLAUDE.md](CLAUDE.md), [app architecture](docs/app-architecture.md) | working on the code |

## Brief Specifications

Keepsake runs on the [Waveshare ESP32-S3-ePaper-3.97](https://docs.waveshare.com/ESP32-S3-ePaper-3.97).

| Item | Information |
| --- | --- |
| Product Name | Keepsake (on ESP32-S3-ePaper-3.97) |
| Product Type | E-paper reader + ambient companion |
| MCU | ESP32-S3R8, dual-core Xtensa LX7 up to 240MHz |
| Memory | 8MB PSRAM, 16MB flash |
| Screen | 3.97-inch black-and-white ePaper, 800 x 480, SSD1677 controller |
| Interaction | Buttons only — this board has no touchscreen (see [Controls](#controls)) |
| Connectivity | 2.4GHz Wi-Fi (802.11 b/g/n), Bluetooth 5 (LE) |
| Audio | ES8311 codec, onboard microphone, NS4150B amplifier, speaker header |
| Sensors | QMI8658 6-axis IMU, SHTC3 temperature and humidity, PCF85063 real-time clock |
| Power | AXP2101 PMIC, 3.7V lithium battery (MX1.25 connector), USB-C charging |
| Storage | microSD card (books, photos, voice notes) |
| AI (optional) | Gemini (cloud) transcription over Wi-Fi; everything else works without it |

## Controls

Keepsake is driven entirely by three physical controls: a rocker, the Back button (labelled BOOT on the board, and called Record in some documents), and the PWR button. There is no touchscreen.

| Control | Action |
| --- | --- |
| Rocker, tilt up / down | Move the selection; hold a tilt to keep moving |
| Rocker, press in ("Select") | Select / confirm |
| Back, tap | Close a menu or leave a list you're inside; otherwise go up a level (to Home from most pages) |
| Back, press and hold | Only with the tagged voice notes on: record, until you let go |
| PWR, tap | Lock the screen, or unlock it |
| PWR, hold ~1s | Open the shutdown confirmation |
| PWR, hold 6s | Hardware power-off, straight from the PMIC, no matter what's on screen |

The 6-second PWR hold bypasses the firmware entirely and always cuts power.

See the [user manual](docs/user-manual.md) for how these controls apply on every screen.

## License and Attribution

Keepsake is licensed under the [GNU GPLv3](LICENSE), like the projects it's built on:
Copyright (C) 2026 Alex Vong ([ALXV](https://github.com/alxv2016)), Copyright (C) 2026 Craig Richards
([mach1na](https://github.com/mach1na)), and the Keepsake contributors.

- **[Chroninkle](https://github.com/mach1na/chroninkle)** by mach1na is the direct upstream; Keepsake forked it at
  v1.0.0. Chroninkle was itself renamed from **Followup** (its name through version 0.5.0).
- **Followup** was a fork of [ALXV's folloup-sticky](https://github.com/alxv2016/folloup-sticky), whose `main` branch
  targets SeeedStudio's reTerminal Sticky and whose `folloup-waveshare` branch ports it to this Waveshare board.
  The device's About page credits both.

Thank you to ALXV and mach1na for the design and implementation Keepsake grows from.

Internal identifiers (`CONFIG_CHRONINKLE_*`, the `chroninkle` CMake project, source symbols) deliberately keep their
upstream names so upstream fixes can still be cherry-picked.

The on-device bitmap fonts are generated from [Nunito](https://github.com/googlefonts/nunito) (interface) and
[Literata](https://github.com/googlefonts/literata) (book text), © their project authors, under the SIL Open Font
License 1.1 (`fonts/nunito/OFL.txt`, `fonts/literata/OFL.txt`). [Quicksand](https://github.com/andrew-paglinawan/QuicksandFamily)
(`fonts/quicksand/`, OFL with the reserved font name "Quicksand") is included unmodified for the font picker (#104).

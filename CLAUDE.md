# CLAUDE.md

> **This repo is Keepsake** (`ekhumbata/keepsake`), a fork of Chroninkle being turned into a cozy e-paper reader +
> ambient companion (a gift device). **Read `docs/plan.md` first**: it is the plan of record, and it wins over
> anything Chroninkle-specific below.
> - **Issues/PRs:** always `--repo ekhumbata/keepsake`, never `mach1na/chroninkle` (the upstream). Work is
>   tracked as milestones + issues there; see "Progress tracking" in `docs/plan.md`.
> - **Workflow:** one issue → one branch (`NN-short-name`) → one PR with `Closes #NN`. End every session with a
>   comment on the issue saying what's done and what's left.
> - **Never commit personal data or secrets** (the friend's name, birthday, Wi-Fi, API keys). The repo is public.
> - Ignore Chroninkle's `v2-dev` / `docs/specs/v2/` process; it isn't Keepsake's.
> - **`docs/guide.md`** is the feature list (✅/🚧/📋/🎁/💤, linked to issues) + how-tos. A PR that changes
>   user-visible behavior updates it (and the feature's status) in the same PR.
> - **Repo layout (#7):** the ESP-IDF project lives in `firmware/` (run `idf.py` there, or `idf.py -C firmware …`
>   from the root). Components are split into `firmware/components/core/` (portable, no ESP-IDF: `epaper_ui`,
>   `design_tokens`, `project_assets`, `page_navigation`), `drivers/` (hardware) and `services/` (`*_service`,
>   `task_config`). `webserver/` is now `web/` and `scripts/` is now `tools/`. Upstream-era docs and history
>   (`CHANGELOG.md`, `docs/todo-archive.md`, `docs/specs/v2/`) still use the old paths.
> - **Power:** the CPU idles at 80 MHz (`cpu_boost`, #16). Work a person waits on (rendering,
>   input handling, feedback sounds) must hold a `cpu_boost::ScopedBoost`, or it runs at a third
>   of the speed. Background work (sync, transcription, waits) doesn't.
> - **Network work** goes through `net_jobs_service::Submit()` (#17): background work as
>   `kBackground` jobs, anything a person is waiting on as `kUser`. With
>   `CONFIG_KEEPSAKE_WIFI_ON_DEMAND` (off by default until checked on the board) the jobs decide
>   when the radio is on; don't hold Wi-Fi up any other way.
> - **Board tests:** when the board is plugged into the computer, `python3 tools/board/run_board_tests.py`
>   runs the on-device checks (self-test, screenshots, UI tour; `--interactive`, `--destructive`, `--flash`).
>   See `docs/board-tests.md` and the `board-check` skill. New hardware features get a self-test check.

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

Keepsake is ESP-IDF v5.5 C++ firmware for the [Waveshare
ESP32-S3-ePaper-3.97](https://docs.waveshare.com/ESP32-S3-ePaper-3.97) (800x480 mono e-paper,
buttons only: no touch controller; ES8311 audio codec + NS4150B amp, AXP2101 PMIC, QMI8658 IMU,
PCF85063 RTC, SHTC3 temperature/humidity sensor, microSD over SDMMC). It's a gift for a
non-technical friend who reads a lot, so it's a cozy e-paper **reader first**: Books (EPUB and
`.txt`) with a Continue reading card on Home, Photos, simple voice notes, a lock screen that
shows a photo, a clock or the date, weather, special days, and setup from a provisioning file
so nothing needs a computer or an API key. `docs/guide.md` has the feature list with statuses.

It's forked from Chroninkle, a voice-first thought-capture app (hold Record, tag the note,
Gemini transcribes it). That whole system is still in the code, **off by default** behind the
setup file's `"voice_notes": true` (see "Voice recording: two flows" below). Names from that
lineage remain on purpose: the `CONFIG_CHRONINKLE_*` Kconfig namespace (menu "Chroninkle
Settings"), `chroninkle_task_config.h`, and the `kFollowupLogo` asset (the original Followup
wordmark, credited on the About page). Don't rename them in passing.

Read `docs/app-architecture.md` before changing firmware architecture, component boundaries,
AXP2101/PMIC integration, board wiring, partition layout, or ESP-IDF configuration: it's the
detailed spec (screen/overlay model, refresh policy, task mapping, GPIO map, dependency
direction). This file is the condensed map; when the two disagree, `docs/app-architecture.md`
wins. Board pin/electrical detail is in `docs/waveshare-epaper-hardware-spec.md`; sleep in
`docs/auto-sleep.md`; battery measurements in `docs/power.md`.

## Commands

**Host unit tests + fuzzers** (`tests/`, see `tests/README.md`) cover the portable
`firmware/components/core/` code and are cheap to run any time, in any session:

```bash
cmake -S tests -B build/tests -G Ninja && cmake --build build/tests && ctest --test-dir build/tests --output-on-failure
```

(With CMake 4, add `-DCMAKE_POLICY_VERSION_MINIMUM=3.5` to the first command: the fetched doctest
still asks for an old CMake.)

The same build renders the **screen gallery** (`tests/gallery/`): every screen as a PNG, with
golden hashes checked by ctest. A UI change updates `tests/gallery/golden.txt` (see
`tests/README.md`).

CI (`.github/workflows/`) runs `firmware.yml` (ESP-IDF v5.5 build with ccache, fails on any
warning, uploads the images), `tests.yml` (unit tests under ASan/UBSan + every fuzz target at once,
30 s each on a PR, 60 s on main, 10 min nightly, from a cached corpus) and `web.yml` (lint, build,
and a check that the embedded portal matches the build) on every PR. A docs-only change
(`docs/**`, `tools/print/**`, `*.md`) skips the firmware and tests jobs; the PR still shows green.

**Do not automatically run firmware builds** — only build when the user explicitly asks, and reuse the
existing `firmware/build/` directory rather than creating a new one (see `AGENTS.md`).
All `idf.py` commands below run from `firmware/` (or pass `-C firmware`).

An ESP-IDF environment must be sourced first (`idf.py` on `PATH`, or set
`IDF_PATH` to a v5.x ESP-IDF checkout). Helper scripts under
`.agents/skills/esp32-firmware-engineer/scripts/` wrap `idf.py` with
environment auto-detection, port auto-detection, and target sync. Point them at
the project with `PROJECT_DIR=firmware` (run from the repo root):

```bash
PROJECT_DIR=firmware ./.agents/skills/esp32-firmware-engineer/scripts/build.sh              # idf.py build
PROJECT_DIR=firmware ./.agents/skills/esp32-firmware-engineer/scripts/build.sh --strict-warnings  # fail if build.log has any "warning:"
PROJECT_DIR=firmware ./.agents/skills/esp32-firmware-engineer/scripts/flash.sh              # build + flash (auto-detects serial port; PORT=... to override)
PROJECT_DIR=firmware ./.agents/skills/esp32-firmware-engineer/scripts/monitor.sh            # idf.py monitor
```

That build wrapper also runs a generic ESP-ADF/ESP-SR compatibility preflight
that false-positives on this repo (it matches keywords inside its own bundled
skill docs, not this project's source — this project uses neither ESP-ADF nor
ESP-SR). Pass `SKIP_PLUGIN_COMPAT_CHECK=1` to skip it. On a fresh checkout
with no `sdkconfig` yet, also pass `ESP_TARGET=esp32s3` (or the wrapper's
`set-target` step will fail to auto-clean a `build/` dir that already has a
`build.log` in it).

Equivalent raw commands (target is `esp32s3`):

```bash
cd firmware
idf.py build
idf.py -p <PORT> -b 460800 flash
idf.py monitor
idf.py menuconfig   # project options live under "Chroninkle Settings"
```

Asset regeneration (icons/logos/fonts are generated C++ compiled into
`firmware/components/core/project_assets`; **never hand-edit the generated files**):

```bash
python3 tools/generate_epaper_project_assets.py   # manifest-driven, regenerates everything from assets/epaper_assets.json
```

See `tools/README.md` for the lower-level per-asset-type generator scripts
and `docs/asset-generation.md` for the pipeline.

### Setup portal (`web/`)

A separate TypeScript + Vite web app, embedded into firmware and served by
`wifi_service`'s HTTP server while the device is in AP setup mode (Wi-Fi
scan/connect, Gemini API key, time/timezone). It is *not* part of the ESP-IDF
build graph — after any frontend change it must be built and its output
manually copied into the component:

```bash
cd web
npm install
npm run dev          # vite dev server at http://localhost:5173 (no backend; point at a real device's AP for live API calls)
npm run build         # tsc -b && vite build -> dist/
npm run lint
cp dist/index.html dist/index.js dist/index.css ../firmware/components/services/wifi_service/portal/
```

`web/` is the source of truth; `firmware/components/services/wifi_service/portal/` is
tracked, generated build output — don't hand-edit it. See `web/README.md`
for the source layout (`src/components/` web components, `src/portal/`
feature controllers/API helpers).

## Architecture

### Layout

- `firmware/main/` — product composition only (not a reusable component). `main.cpp` is
  a one-line `app_shell::Run()` call. `app_shell.cpp` is an **orchestration
  layer only**: startup ordering, event wiring, policy composition — no
  hardware/protocol/display/power logic (see `AGENTS.md`). Everything else
  under `firmware/main/` is an "app-runtime helper" that composes service state into
  neutral UI/interaction contracts; each feature page has a
  `{runtime, coordinator, interactions}` trio (`book_list_page_*`, `book_reader_page_*`,
  `voice_notes_page_*`, `settings_display_page_*`, ...; `photo_page_runtime` is a runtime
  only). Cross-cutting helpers: `lock_screen_runtime` (photo/clock/date lock screen),
  `power_key_runtime` (PWR decode), `power_log_runtime` (#5), `battery_runtime` (#84),
  `special_days_runtime` (#85), `saved_networks_runtime` (#43), `test_console_runtime`
  (the `kst` board-test console).
- `firmware/components/core/` — portable, ESP-IDF-free code, built and unit-tested on the
  host (`tests/`): the UI (`epaper_ui`, `design_tokens`, `project_assets`, `page_navigation`)
  and the logic behind Keepsake's features (`book_formats`, `book_layout`, `book_reader`,
  `epub_engine`, `library`, `cover_image`, `photo`, `voice_notes`, `ambient`, `weather`,
  `greeting`, `battery_ux`, `net_jobs`, `provisioning`, `wifi_networks`, `firmware_update`,
  `crash_report`, `board_test`). New logic goes here when it can, with tests.
- `firmware/components/drivers/` — hardware drivers. Generic ones (`pcf85063`, `qmi8658`,
  `shtc3`, `sd_card`, `epaper_panel`, `i2c_device`) are board-agnostic and must not depend on
  `board`. `board` (`waveshare_board`) centralizes Waveshare-specific pin/bus assignments,
  PMIC rail bring-up, and the shared audio codec instance (including putting it to sleep).
- `firmware/components/services/` — the `*_service` components that compose `board` + a
  driver (or a `core/` component) into product policy, e.g. `display_service` = `board` +
  `epaper_panel`, `power_service` = `board` + `axp2101` + `pcf85063`, `photo_service` =
  `storage_service` + `photo`. Plus `task_config` (task priorities/cores), `cpu_boost` (#16),
  `big_stack` (#203), `net_jobs_service` (#17), `ota_service` (#40),
  `crash_report_service` (#41), `provisioning_service` (#42), `weather_service` (#37),
  `climate_service` (#38) and `app_state_service` (device settings in NVS).
- `epaper_ui` — reusable e-paper presentation primitives (status bar, footer, modals, toast,
  keyboard, timeline list, sticky note, menus, cards, the mascots) *and* all full page
  renderers. It depends on `design_tokens` + `project_assets` only, never on app services —
  page renderers live here (not in `firmware/main/`) because `display_service`, a component,
  draws them and cannot depend on `main`. The screen gallery (`tests/gallery/`) renders them
  on the host.
- `design_tokens` — header-only shared spacing/grayscale/typography/sizing constants.

### Dependency direction

```
app/main -> power_service -> board -> axp2101 / pcf85063 -> ESP-IDF I2C/GPIO drivers
         -> feedback_service -> system_sound_service -> audio_hal -> ESP-IDF I2S driver
         -> storage_service -> sd_card -> ESP-IDF SDMMC/FATFS drivers
         -> recording_service -> board (GetAudioCodec) -> audio_hal
         -> playback_service -> board (GetAudioCodec) -> audio_hal
         -> voice_memo_service -> recording_service / playback_service / gemini_service
         -> display_service -> board -> epaper_panel -> ESP-IDF SPI/GPIO drivers
         -> imu_service -> board -> qmi8658 -> ESP-IDF I2C driver
         -> climate_service -> board -> shtc3
         -> *_service -> core/* (portable logic)
```

`epaper_ui` -> `design_tokens` + `project_assets` (never app services). `core/` components
never include ESP-IDF headers. Full detail: "Dependency Direction" in
`docs/app-architecture.md`.

### Screens, overlays, and the refresh system (the trickiest part of this codebase)

- Screens (`display_service::ScreenId`) are mutually exclusive full-screen underlays:
  `kHome` (the dashboard: greeting, Continue reading card, menu), `kBookList`,
  `kBookReader`, `kPhotos`, `kVoiceNotes`, `kOnboarding`, `kLockScreen`, the Settings hub
  `kSettings` and its pages (`kWifi`, `kTime`, `kSettingsStorage`, `kSettingsDisplay`,
  `kSettingsAbout`, `kSettingsTodos`, `kSettingsTopics`), and the tagged-notes pages
  (`kNotes`/`kTodos`/`kFollowUp` two-level timelines, `kDetails`, `kTopicsBrowse`,
  `kTopicEntries`, `kTopicSummary`).
- Overlays composite on top, z-order keyboard → toast → select modal → card
  modal → sticky note. Cards such as the welcome note, special days, Charging/low battery,
  "Keepsake updated" and "Let's reconnect" are card modals. Every page-owned screen implements
  a shared target contract (`resolve_touch_target` / `focus_touch_target` /
  `activate_touch_target`, dispatched centrally in `firmware/main/page_input_runtime.cpp`);
  the "touch" names are vestigial from the Sticky port — **this board has no touch
  controller**, so it's only roving-focus plumbing for the buttons.
- All repaints route through `firmware/main/ui_refresh_runtime.cpp`, a keyed
  latest-wins worker (one `SurfaceKey` per page + `kOverlay`/`kLockScreen`/
  `kStatusBar`/`kFooter`). **The overlay rule**: while `overlay_runtime::
  IsInputCaptured()` is true, underlay (page/status/footer) refreshes are
  suppressed — state still updates, only the screen repaint is skipped — so a
  modal/keyboard doesn't cause laggy underlay rebuilds or starve the idle task.
  Every new `SurfaceKey` needs its own `SurfaceIndex`, or it silently aliases
  onto slot 0 and can clobber another surface's pending refresh.
- **Boot refresh policy**: the very first panel paint must be a single full
  refresh of the first screen (onboarding or home). Every service-event
  handler that could repaint during startup must gate on `s_startup_complete`
  (via `ScreenActiveForRefresh`) so nothing partial-refreshes before that. Home's first paint
  skips the Continue reading card (#203), so a bad book can't stop start-up.
- **The SSD1677 panel cannot do windowed/region partial refresh** — this was
  proven empirically and against the datasheet. "Partial refresh" here always
  means change-detected *whole-screen* partial (diff against a retained shadow
  framebuffer, drive only changed pixels). Do not attempt to reintroduce
  windowed refresh. Portrait `x` maps onto the panel's gate line
  (`raw_y = height - 1 - x`), which is why a large fill with a gate-periodic
  dither pattern produces visible banding on a partial refresh.
- **Image decoding** (covers, photos) runs through `big_stack::Run()` (#203): stb_image and
  TJpgDec need more stack than the 8 KB UI tasks have. The work must not touch flash (NVS,
  OTA) because the worker's stack is in PSRAM.

### Input

Three controls: the rocker (`UP`/`DOWN` tilt, `FN` press in), the **Record** button
(`ACTION`, the BOOT/GPIO0 strap; called **Back** in the user docs and the printed guide) and
**PWR**.

- Input precedence: overlay focus first, then footer, then page targets. `UP`/`DOWN`
  press-down move roving focus; holding keeps moving (continuous scrolling in an entered
  control, page turns in the reader, chapter skips in an EPUB). The rocker press is
  select/confirm (`button_service::IsSelectButton`).
- A quick Record press is the app-wide Back (`button_service::IsBackGesture`, #201): it
  closes an open menu/list without choosing, answers a question with its safe choice
  (Cancel / Not now), exits an entered control, and otherwise `app_shell`'s
  `NavigateUpFromCurrentScreen` goes up a level (a Settings page → Settings, anything else →
  Home). On the Voice notes page it also stops a take.
- Holding Record records a tagged note only with the tagged voice notes on, and never on the
  Voice notes page.
- `PWR` is not a GPIO button: it's wired to the AXP2101 and surfaces as PMIC interrupts.
  `power_key_runtime` decodes them on the PMIC driver's IRQ task into a short press
  (lock/unlock) or a long press (the shut-down question); a press that wakes the device only
  wakes it. `app_shell` then hands the press to the input task (`InputCallbackDispatcher`,
  #199): the IRQ task's small stack overflowed doing the work itself. A 6 s hold is a hardware
  rail cut that never reaches the firmware.
  `kst press pwr short|long` injects presses for board tests.

### Voice recording: two flows

Both share one recorder (`recording_service`, PSRAM chunks, 16 kHz mono) and
`playback_service`. `app_shell` routes the recorder's events to whichever flow owns the take:
`voice_memo_service` while `voice_memo_service::OwnsRecorder()`, else
`recording_session_service`.

- **Simple voice notes (#207), always on.** Home → Voice notes → **+ New note**: a press
  starts (`voice_memo_service::StartRecording`, start cue over the first moment), the next
  rocker press or Record press stops, 45 s cap (`voice_notes::kMaxNoteMs`; the cap is per take
  via `recording_service::Arm(max_ms)`). Saved straight to `/voice-notes/<YYYYMMDD-HHMMSS>.wav`
  (named from UTC when the clock isn't set, #209). With a Gemini key a `net_jobs` job
  transcribes notes without text into `<id>.txt` (three tries per note per start-up); without
  a key nothing AI shows. Locking stops a take (it's saved) or a playback. Portable naming,
  lengths and labels are in `core/voice_notes`; the page is `voice_notes_page_*`.
- **Tagged voice notes (Chroninkle's), off by default** (#193):
  `app_state_service::VoiceNotesEnabled()`, set only by the setup file's `"voice_notes"`.
  When off: Home's menu is Books, Photos, Voice notes (no task bar), the footer has no mic or
  sticky-note icons, Settings has no Todos/Topics, holding Record does nothing, and the lock
  screen has no todo list. When on, `recording_session_service` owns a press-and-hold take as
  a phase machine:

  ```
  kIdle -> kArmed -> kStartCue -> kRecording -> kStopCue -> kPlayingBack
        -> kAwaitingTagSelection -> kSaving -> kTranscribing -> kComplete
  ```

  Capture starts *before* the start cue finishes (waiting would swallow the first word); a
  release during `kStartCue` defers the finish instead of dropping it. After the stop cue the
  take is replayed from PSRAM (`playback_service::PlayClip`) *before* it's saved, so the tag
  menu's `Discard` never touches the SD card. The cap is 10 s. `recording_archive_service`
  owns `/recordings` and `/todos` (Notes, Todos, Follow up, the lock screen's todos),
  `topic_service` the topics, `transcription_service`/`transcription_retry_service`/
  `summary_service` the Gemini work.

Auto-sleep is blocked while recording or `playback_service::IsPlaying()`.

### Power, sleep and locking

- The CPU idles at 80 MHz; see the `cpu_boost` note at the top.
- There is no power latch: the AXP2101 holds every rail (DC1/ALDO1-3), and the e-paper panel
  owns a dedicated `SPI3_HOST` (no bus guard). `power_service::RequestShutdown()` clears
  PCF85063 alarm/timer interrupts, then `Axp2101::PowerOff()` cuts every rail, also with USB
  plugged in (checked on the board, 2026-12). Switching on needs a ~1 s PWR hold
  (`SetPowerKeyPressOnTime(k512Ms)`). The rails stay up across `esp_light_sleep_start()`
  with no latch to preserve.
- Sleep stages (`docs/auto-sleep.md`): `device_sleep_service` owns policy, timers and
  blockers only; `firmware/main/device_sleep_runtime.cpp` owns IMU polling (QMI8658), display
  sleep and light sleep. Defaults: display rests after 3 min, auto-lock at 10 min (Settings →
  Display & sound → Auto-lock, #190), light sleep at 10 min or the auto-lock time if longer,
  and on battery a full power-off after 2 h (#81, via a timer wake from light sleep; skipped
  while the clock lock screen shows). The codec and amp are off during light sleep (#57).
- The lock screen (`lock_screen_runtime`) is Photo (default), Clock (#38: repaints every
  5 min while resting, via a timer wake in light sleep; "Good night" 23:00-07:00) or Date
  (with the tagged notes on, plus pending todos).
- The power log (#5, `power_log_runtime`) appends rows to `.keepsake/power.csv`; see
  `docs/power.md`.

### Task/core mapping

App FreeRTOS tasks use the shared table in
`firmware/components/services/task_config/include/chroninkle_task_config.h`. CPU0 =
system/network (Wi-Fi, timezone sync, net jobs — alongside ESP-IDF's own main
task/esp_timer/Wi-Fi driver); CPU1 = product hardware/UI (audio capture, storage, sound
feedback, sleep-driven display transitions, PMIC IRQ servicing). Add new tasks to
`task_config` with a one-line ownership rationale rather than hardcoding priority/core
literals. Internal RAM is tight (#150): stacks that never touch flash can live in PSRAM.
Full priority table: "Task Mapping" in `docs/app-architecture.md`.

### Audio (ES8311 codec, full duplex)

`audio_hal` wraps the ES8311 codec over I2S0 at a single 16 kHz full-duplex clock, chosen to
match the recording/Gemini pipeline so nothing needs resampling. While awake, `board` keeps
codec output (and the NS4150B power-amp enable) on — per-event PA toggling was rejected
because cues and clip playback share the one output and toggling clipped whichever stream
started second. Light sleep is the exception: `waveshare_board::SetAudioSleeping()` closes the
codec and drops the amp, and reopens them on wake (amp last). Volume (Low/Medium/High,
#205) is a codec setting from `app_state_service`. `system_sound_service` owns the decoded
sound-cue catalog and serializes cue playback; `feedback_service` maps app-level events
(startup, lock/unlock, button clicks, shutdown, errors) onto those cues without exposing
codec details to `app_shell`. `playback_service` streams a clip to the codec (from SD or
straight from `recording_service`'s PSRAM chunks).

### Gemini (optional)

Keepsake must be fully usable with no Gemini key. `gemini_service` owns API key
precedence/readiness; `transcription_service` and `summary_service` own the tagged notes'
Gemini flows, and `voice_memo_service` transcribes simple voice notes itself through
`gemini_service`. See `docs/gemini-service.md`.

### NVS namespaces / build-time Kconfig

Runtime settings persist under service-owned NVS namespaces: `wifi` (saved networks, up to
5), `timezone` (`enabled`, `tz_name`, `location`, `time_src`, `ntp_sync`, `ntp_epoch`),
`app_state` (onboarding, reader text size, lock screen mode, button sounds, voice notes,
auto-lock, volume, personal settings from the setup file), `photos`, `weather` and `ota`.
Build-time defaults live under `Chroninkle Settings` (`idf.py menuconfig`):
`CONFIG_CHRONINKLE_WIFI_*`, `CONFIG_CHRONINKLE_TIME_SYNC_DEFAULT_ENABLED`,
`CONFIG_CHRONINKLE_DEFAULT_TIMEZONE_NAME`, `CONFIG_CHRONINKLE_GEMINI_API_KEY`,
`CONFIG_CHRONINKLE_AUTO_SLEEP_*_TIMEOUT_SECONDS`, `CONFIG_CHRONINKLE_AUTO_SLEEP_POWER_OFF_MINUTES`,
`CONFIG_KEEPSAKE_TEST_CONSOLE`; `CONFIG_KEEPSAKE_WIFI_ON_DEMAND` is in `net_jobs_service`'s
Kconfig. Saved NVS Wi-Fi credentials always take precedence over built-in sdkconfig
credentials.

**Local test builds vs. release builds**: the project's `firmware/sdkconfig` (gitignored, tied to
the default `firmware/build/` directory) is a personal dev config -- it's fine to hand-edit real
Wi-Fi/Gemini values directly into its `CONFIG_CHRONINKLE_WIFI_STA_SSID`/`_PASSWORD`/
`GEMINI_API_KEY` lines (or set them via `idf.py menuconfig`) so a test flash doesn't need
the on-device setup portal every time. **Never carry those into a release build.** Build
release artifacts into a separate directory with their own config path so they only ever
trace back to the tracked `sdkconfig.defaults` (empty credential fields), e.g.:

```bash
cd firmware
rm -f sdkconfig.release   # force a fresh regenerate from sdkconfig.defaults, not a stale one
idf.py -B build-release -D SDKCONFIG=sdkconfig.release set-target esp32s3
idf.py -B build-release -D SDKCONFIG=sdkconfig.release build
```

This never touches the local dev `sdkconfig`, so there's no risk of forgetting to restore
personal credentials afterward, and no risk of a release accidentally shipping them.

## Working conventions

- Keep `firmware/main/app_shell.cpp` an orchestration layer — before adding logic
  there, ask whether it belongs in a service/component or a focused runtime
  helper instead (`AGENTS.md`).
- Generic drivers under `firmware/components/drivers/` (`pcf85063`, `qmi8658`, `shtc3`,
  `sd_card`, `epaper_panel`) must stay board-agnostic: take an already-initialized
  bus/device handle and pins/config from the caller, never read `board`
  directly. `axp2101` and `audio_hal` stay app-agnostic in the same sense —
  what a power-key press or a sound cue *means* belongs in `firmware/main/` or
  `feedback_service`, not the driver.
- Don't hand-edit generated files: `firmware/components/core/project_assets/generated_*`,
  `firmware/components/core/epaper_ui/generated_epaper_fonts.*`, and
  `firmware/components/services/wifi_service/portal/*` (regenerate via the tools/build steps
  above instead).
- `GPIO0` (`ACTION`/BOOT button) is the boot/download strap pin and must read
  high at reset — it's only ever pulled low by a button press, never held
  during startup.
- `docs/user-manual.md` is the end-user manual and `docs/guide.md` the feature list; both
  must stay in sync with behavior. Whenever a change adds, removes, or changes user-visible
  functionality (a new screen, a changed control, a renamed button, a different flow),
  update them in the same PR (and `tools/print/guide.html`, the printed guide, if it covers
  it: rebuild `docs/print/keepsake-guide.pdf` with `tools/print/build_guide.py`). The manual
  describes actual behavior in plain, user-facing terms; the setup file's fields are in
  `docs/creator-manual.md`.
- Keepsake uses Semantic Versioning (`docs/versioning.md`). Every branch that changes
  firmware/webapp behavior bumps `firmware/version.txt` (MINOR for a feature, PATCH for a fix
  or a behavior-neutral code change) and adds a `CHANGELOG.md` entry under
  `## [Unreleased]`, in the existing `### Added` / `### Changed` / `### Fixed` headings
  (don't start new duplicate ones). Docs-only changes don't bump.
- A UI change updates the screen gallery's `tests/gallery/golden.txt` (see
  `tests/README.md`) and says why in the PR.
- `docs/todo.md` and `docs/todo-archive.md` are Chroninkle's; Keepsake tracks work as GitHub
  issues (see the note at the top of `docs/todo.md`).

## Agent skills

### Issue tracker

GitHub Issues on `ekhumbata/keepsake` via `gh` (always pass `--repo ekhumbata/keepsake`; the fork otherwise defaults to the upstream). Milestones, labels and workflow: "Progress tracking" in `docs/plan.md`.

### Triage labels

Default five-role vocabulary (`needs-triage`, `needs-info`, `ready-for-agent`, `ready-for-human`, `wontfix`). See `docs/agents/triage-labels.md`.

### Domain docs

Single-context: root `GLOSSARY.md` + `docs/adr/`, both created lazily. See `docs/agents/domain.md`.

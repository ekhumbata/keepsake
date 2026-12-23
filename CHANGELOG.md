# Changelog

All notable changes to Keepsake (forked from Chroninkle at 1.0.0; Chroninkle
was renamed from Followup at 0.6.0) are documented here. Format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/); versioning follows
[Semantic Versioning](docs/versioning.md). History prior to 0.2.0 is available
via `git log`, not backfilled here.

## [Unreleased]

### Added

- **`kst sleep [ms]`** and `run_board_tests.py --sleep N` (#231): the board console can put Keepsake
  into light sleep and wake it as a press would, to repeat many times unattended.
- **Your own words on personal days** (#229). The setup file's new `birthday_message`,
  `anniversary_message` and `first_date_message` replace the built-in line on those days' cards;
  the title, year count and picture stay. A message put in a date field by mistake now says which
  field it belongs in. `"start_fresh": true` forgets what an earlier setup file saved.
- **`kst time YYYY-MM-DD HH:MM`**: the board console can set the clock (local time), like Settings → Time.
- **Simple voice notes** (#207). Home has a new **Voice notes** row (third, after Books and
  Photos, whatever the setup file says). **+ New note** records with a press, not a hold:
  the start sound plays, a Recording panel with Mochi shows, and pressing the rocker in (or
  tapping Record) stops it; it stops itself at 45 s (the recorder's cap is now per take:
  `recording_service::Arm(max_ms)`, 10 s for the tagged notes as before). The note is saved
  to `voice-notes/<local time>.wav` on the SD card and opens: Play/Stop, Delete (asks
  first), and its transcript in a scrollable panel. With a Gemini key, a `net_jobs` job
  transcribes notes without text (straight away after a recording, else on the next
  connection; three tries per note per start-up) and saves `<id>.txt`; the note says
  "Transcribing..." meanwhile. Without a key nothing AI shows. New `voice_memo_service`,
  portable `voice_notes` core (names, lengths, labels; unit tested) and
  `epaper_ui::DrawVoiceNotesPage`. Holding Record on this page no longer arms the tagged
  recorder, and locking stops a take (it's saved) or a playback. The printable guide has a
  Voice notes section.

- **Volume** (#205). Settings → Display & sound has a new **Volume** row: Low, Medium or High,
  stepped in place like Auto-lock. High is the full level it always played at (codec 100,
  0 dB); Medium and Low are 6 and 12 dB quieter (codec 88 and 76). Each change plays the volume
  cue at the new level, even with button sounds off. Saved on the device, applied at start-up
  as soon as the sound chip is up, and kept across sleep. A failed volume register write now
  logs instead of restarting the board.
- **`kst press pwr short|long`** (#199): board tests can press PWR too.
- **A clock lock screen** (#38). Settings → Display & sound → **Lock screen** now steps through
  Photo (default), **Clock** and Date. The clock shows a big clock, the date, the weather with
  today's high/low, the temperature and humidity indoors, and this month, and repaints every
  5 minutes while resting, from display sleep and from light sleep via a timer wake that goes
  straight back to sleep. From 23:00 to 07:00 it shows "Good night" with a sleeping Mochi and
  doesn't update. Keepsake doesn't switch itself off after 2 hours while the clock shows. The
  layout comes from the earlier draft (#135).
- **A power log on the SD card** (#5). `.keepsake/power.csv` gets a row at start-up, before
  shutdown, around every light sleep and every 15 minutes while awake: battery mV and %, USB,
  charging, and the time spent awake, resting and in light sleep since start-up. One night's
  rows give the real drain per stage; `docs/power.md` explains how to read it and holds the
  baseline.
- **Bookworm's "oops" card** (#29). A book that can't be opened now shows Bookworm, a short
  title and plain words, and "Press Back to return to your books", instead of the message
  flowed in as page text. The reader looks at the file's first bytes before opening an EPUB,
  so a PDF or Kindle file renamed to `.epub` says what it really is, and an SD read error says
  so rather than "empty".
- **Books-first Home** (#23). Once a book has been opened, Home shows a **Continue reading**
  card under the greeting (cover, title, author, % read), selected on arrival: one press opens
  the book where it was left, and Back returns to Home. Read from the library's cached index, so
  Home doesn't walk the books folder. The card is now a shared widget (`continue_reading`) used
  by the shelf too. The printed guide's reading steps start from it.
- **Switches itself off after 2 hours left alone on battery** (#81). Light sleep now sets a
  timer for it, and at that wake, still on battery and untouched, Keepsake powers off without
  touching the screen: the lock screen (or photo) stays on the paper. Hold PWR for a second to
  start it again. Plugged in, it never switches off. `CONFIG_CHRONINKLE_AUTO_SLEEP_POWER_OFF_MINUTES`
  (120; 0 turns it off).
- **Auto-lock** (#190). Left alone for 10 minutes (no buttons, not moved), Keepsake now locks
  itself, quietly, the way a PWR tap would: the lock screen (or photo), and a PWR tap goes
  straight back to where you were. Settings → Display & sound → **Auto-lock** sets 5, 10 or 30
  minutes or Never; each press of the row steps to the next choice. It doesn't lock during the
  first-time introduction, a shutdown prompt or USB drive mode.
- **Self-test: charging** (`kst selftest`). Reads the charger straight from the AXP2101: its
  phase (precharge / constant current / constant voltage / done), the target voltage, current
  and cut-off actually programmed (4.2 V, 400 mA, 25 mA), the battery and USB voltages and the
  chip's temperature, so a full charge can be watched ending at 4.2 V. `warn` if the target
  isn't 4.2 V or the chip is over 70 C.
- **Settings → Display & sound** (#164), with **Lock screen shows** (moved from Settings →
  Todos, where nobody would look for it) and **Button sounds** (#163): Off silences the menu
  clicks and the picker cue; recording, lock/unlock, start-up, shut-down and error sounds
  still play (`feedback_service::SetButtonSoundsEnabled`, NVS `app_state/btn_sounds`).
- The hub's **Manual** button is now **Replay the introduction** on About, so the eight
  headings fit above the footer.
- **Set up now, give later** (#161). `"show_intro": true` in the provisioning file makes the
  first-run introduction and welcome note wait for the next start: the import start goes to
  Home ("All set up!"), and the next time it's switched on it greets the person as if it were
  new. A wrong value (`"yes"`) is refused with a plain reason like every other field.
- **Lock screen photo** (#148). Settings → Todos → **Lock screen shows**: Todos (as before)
  or **A photo**: a random photo from `/photos`, full screen, with the status row and the lock
  icon on top, a different one each lock. The next one is chosen and prepared in the
  background after each lock so locking stays quick. The shutdown frame uses a photo too, so
  a switched-off Keepsake shows one. Falls back to the todos with no card or no photos.
  `DrawPhotoCentered` is now shared by the photo viewer and the lock screen.
- **A personal note on the About page** (#149). The provisioning file's new `about_message`
  (up to 400 bytes) is shown on Settings → About; like the other personal values it lives on
  the device, never in the repo. The upstream credits shrink to one small line under Back
  ("Built on Chroninkle (mach1na) and Followup (ALXV Labs). GNU GPL v3.").
- **Photos** (#136). Home has a **Photos** row that opens a full-screen viewer.
  - The rocker flips through the photos (oldest first, wrapping round) with a full
    refresh each. A press hides or shows the caption ("First date, May 20, 2019" and
    "3 / 12"). A quick Record press goes back to Home.
  - It opens at the last photo seen.
  - `photo_service` lists `/photos` (up to 500, two folder levels) and caches each
    prepared photo in `/.keepsake/photo-cache`. It prepares the neighbours of the photo
    on screen in the background, on a low-priority task.
  - Big JPEGs are decoded at 1/2 to 1/8 scale with the ROM's TJpgDec, so 12 MP phone
    photos fit in memory. Everything else goes through `core/photo`.
  - Empty and can't-open states with Mochi say what to do (HEIC → save as JPEG; too big
    → a smaller copy).
- **Photos groundwork** (#136).
  - `core/photo` (host-tested, fuzzed): EXIF orientation and date, the eight orientations,
    fitting to the 480x760 photo area, auto-levels, preparing a photo for the 1-bit panel,
    format sniffing (HEIC/WebP get a plain answer), and captions and oldest-first order
    from file names.
  - `cover_image` exposes `DecodeGray` and `Resample` for it.
  - `tools/photos/prepare_photos.py` (+ tests) readies Eric's photos for the SD card and
    refuses to write inside the repo.

- **Weather on Home** (#37), with no API key. From Open-Meteo, for the provisioning file's
  `weather_location` (a town name, looked up once and cached, or "lat, lon").
  - `core/weather` (host-tested, fuzzed): URLs, the geocoding and forecast answers,
    weather codes in words, °C/°F, the NVS cache, and when a report is shown, aged
    ("updated 2 h ago") or hidden (after 6 h).
  - `weather_service` checks every 10 minutes and fetches hourly as a background network
    job. A failed fetch retries on the next connection.
  - Home shows "8C, light rain" under the greeting. The degree sign waits for the font
    work (#104). Kconfig `KEEPSAKE_WEATHER_ENABLED` and `_FAHRENHEIT`.
- **Settings → Saved Wi-Fi** (#43). A new heading lists the networks Keepsake
  remembers, most recent first, with "(connected)" on the current one. Picking one asks
  "Forget this Wi-Fi?", and **Forget** removes it (`wifi_service::ForgetNetwork`), with a
  toast either way. With none saved, a toast points to Network.
- **Charging card and low-battery nudges** (#84).
  - Plugging in the charger shows a **Charging** card with Mochi (new `charging` sprite)
    and the percentage. It closes by itself after ~16 s or when unplugged.
  - At 20% a passing note says to charge soon. At 10% and 5% a card with a sleepy Mochi
    (new `sleepy` sprite) asks to plug in. Each shows once per discharge, and charging
    re-arms them.
  - The status bar's percentage is smoothed (`core/battery_ux`, host-tested): it only goes
    down on battery and only up while charging.
  - `firmware/main/battery_runtime.cpp` watches power_service's cached readings on a small
    low-priority task.
- **A new first-run introduction** (#86). The inherited voice-notebook carousel, with its
  Followup artwork, is replaced by seven slides for Keepsake:
  1. "Hi, <name>!" with Bookworm and Mochi together (a new `hello` sprite);
  2. Meet Bookworm (your books);
  3. Meet Mochi (company, notes, special days);
  4. the rocker;
  5. Back and voice notes, with the AI line only when a Gemini key is set;
  6. resting and power;
  7. Wi-Fi: "All set" when the provisioning file brought a network, otherwise "One last
     thing".

  Without Wi-Fi, closing it offers a **Let's get online** card. **Set up** opens the
  phone setup hotspot; **Later** goes on. The welcome note follows on Home, now with
  Bookworm and Mochi on it.

- **Updates over the air** (#40). Once a day (and from Settings → About → **Check for
  updates**) Keepsake looks at the latest GitHub release, downloads a newer firmware into
  the other app slot over HTTPS, and checks its size, SHA-256 and app header before it can
  start. The update starts the next time the device goes to sleep (quietly, without the
  start-up sound), on any restart, or from **Restart to update**. A new firmware has to
  reach Home with a working display, and a working SD card if it had one, and keep running
  for 20 s. Otherwise the device goes back to the previous firmware (rollback was already
  enabled) and never offers that version again. After a good update, Home shows a
  "Keepsake updated" card with Mochi and the release's notes (`firmware/whats_new.txt`).
  Background checks wait for 30 % battery (15 % when asked) or USB.
- **Release workflow** (`.github/workflows/release.yml`): pushing a `vX.Y.Z` tag that
  matches `firmware/version.txt` builds with the tracked defaults only and publishes the
  OTA image, a full-flash image, `latest.json` (`tools/release/make_manifest.py`) and
  `SHA256SUMS`. A tag with a suffix (`v1.22.0-rc1`) makes a prerelease, which devices
  never install on their own.
- Board tests: the self-test reports the app slots and update state, and the console gains
  `kst ota [check|restart|fail-next yes|clear-bad]`. `run_board_tests.py --ota` rehearses
  a forced rollback and then a real install.

- **Special days with the mascots** (#85, #20). Besides the birthday: the anniversary
  and the first date ("Happy 5th anniversary!", "7 years since your first date" when the
  year is given), days of your own from the provisioning file (`special_days`: date,
  title, message), and Christmas, New Year's Day, Valentine's Day and Halloween (choose
  with `holidays`). On the day, Home's title says so, and the first time Home shows that
  day a card with a pixel mascot wishes them well.
- **Bookworm and Mochi**, placeholder 1-bit pixel-art mascots (#20), drawn by
  `tools/draw_mascots.py` into `assets/mascots/`: their everyday look and festive
  versions (party hat, Santa hat, fireworks, hearts, the two together, a flower, a
  pumpkin, sparkles).
- **"Let's reconnect"** (#43). When the saved Wi-Fi turns the password away (it was
  probably changed) and every saved network has been tried, Keepsake shows a card once
  per start-up; **Set up** turns on its setup hotspot and opens the Wi-Fi page. Being out
  of range doesn't trigger it.
- **Personal touches** (#85). With a name in the provisioning file, Home alternates its
  usual prompts with a greeting ("Good evening, Sam"); on the birthday it reads "Happy
  birthday, Sam!" all day (Feb 29 birthdays on Feb 28 in other years). The welcome
  message from the provisioning file shows once as a card on the first Home (after
  onboarding, if that's showing); a new provisioning file with a new message shows it
  again.

- **Board tests** (#15). A test console in the firmware (on by default, USB serial,
  `kst ...` commands) and `tools/board/run_board_tests.py` on the computer: plug the board
  in and run it for a self-test of every chip (PMIC, RTC, IMU, sensor, SD card, display,
  memory, Wi-Fi), real screenshots of the panel, an SD card round trip and a UI tour with
  simulated button presses; optionally a by-hand button check, a forced crash and a broken
  provisioning file. See `docs/board-tests.md`.
- **Crash reports on the SD card** (#41). After a crash (panic, watchdog or brownout)
  the next start writes `/.keepsake/crash/crash-NNN.txt` with the reset reason, the
  crashed task and backtrace, and the last log lines from before the crash, plus the core
  dump as `crash-NNN.elf`. The last 10 are kept. Nothing is shown on screen.
- **Several saved Wi-Fi networks** (#43). Keepsake remembers up to five networks,
  joins the most recently used one, and tries the others in turn when it stops
  answering. Networks from a provisioning file are all saved (the first one is used
  first). Forgetting a network now forgets just that one.
- **Provisioning file** (#42). Put `.keepsake/provision.json` on the SD card (format:
  `provision.example.json`) and Keepsake imports it at start-up: Wi-Fi network,
  timezone, Gemini key, and the friend's name, birthday, welcome message and weather
  location. It then overwrites and deletes the file and shows "All set up!". A file with
  mistakes imports nothing and gets a `provision-problems.txt` next to it saying what to
  fix.
- **Continue reading, with the cover** (#27). The top of the Books screen shows the book
  you're reading: its cover (dithered to black and white), title, author and a progress
  bar. Covers are decoded once and kept in `books/.cache/`.

- **`.txt` books in any common encoding** (#27). UTF-16 (Notepad's "Unicode") and old
  Windows/Latin-1 files used to show as garbage; the encoding is now detected when the
  book opens. Accented letters no longer split words in two (`naive`, not `nai ve`).

- **Hold to skip a chapter** (#28). In an EPUB, holding the rocker down jumps to the
  next chapter; holding it up goes back to the start of this chapter, or the one
  before if you're already there.

- **Bookmarks** (#28). The reader menu has **Add bookmark** / **Remove bookmark** and,
  once a book has some, **Bookmarks** to jump back to one. A bookmarked page shows a
  small ribbon in the top right corner. They're kept in a `.bm` file next to the book
  (deleted with it), and they stay put when the text size changes.

- **Go to a point in a book** (#28). The reader menu has **Go to...**: 0%, 10%, ...
  100%, with the nearest one to where you are highlighted. Works for EPUB and `.txt`.
  EPUB progress now weighs chapters by their size, so a short preface no longer
  counts as much of the book as a long chapter.

- **Text size for books** (#28). The reader menu has **Text size**: Small, Medium or
  Large (Literata at 19, 22 or 26 px). Changing it keeps you on the same passage and
  is remembered on the device. `.txt` books now use Literata too, so the size applies
  to them as well.
- **Reader menu with Contents** (#28). Pressing the rocker while reading opens a
  menu: **Contents** lists the book's chapters (with the current one highlighted)
  and jumps straight to the one you pick; **Back to books** returns to the shelf.

- **A proper library shelf** (#27). Books shows each book's real title (from the
  EPUB itself, or a tidied-up file name for `.txt`) instead of the file name, with
  how far you've read (`Emma - 42%`, `Done`). The book you're reading is at the top,
  then the rest A to Z. Books in subfolders of `books` are found too. Titles and
  progress are remembered in a small hidden `.library` file in the books folder.
- **EPUB books** (#26, #28). `.epub` files in the `books` folder now show up in
  Books next to `.txt` files and open in the reader: real chapters, headings, bold,
  lists and scene breaks, laid out for the screen. Tilting the rocker turns pages
  across chapters; the bottom line shows the chapter, the page within it and how far
  through the book you are, and your place is remembered. Locked (DRM), damaged and
  other unreadable files show a short, friendly explanation instead. Italics,
  pictures and a proper book font come later.

- **CPU frequency scaling** (power management, #16). The CPU idles at 80 MHz and runs
  at 240 MHz only while something a person is waiting on is happening: drawing the
  screen, handling a button, playing a feedback sound. Saves battery while idle;
  page turns and button response should feel the same (to be confirmed on the
  device). New "Keepsake power management" menuconfig options; automatic light
  sleep is still off.

### Changed

- **Plainer words** (#22): Storage says **Connect to computer** / **Disconnect** instead of OTG, and
  "SD card" instead of "Ext storage"; the shut-down question says how to start again. The Wi-Fi and
  Time pages have simpler titles.
- **Introduction**: "Going back" has its own picture (it showed a microphone and "Hold to record"),
  and "Rest and power" says to tap the power button to wake it: Back doesn't unlock.
- Home's short menu has no lines between the rows; one stray line showed, depending on the selection.
- New built-in lines for the Christmas and Valentine's Day cards (#229).
- **No `SDPROBE.TXT` left on the card** (#219): the start-up card check deletes its test file.
  `kst rm` can also remove an empty folder.
- **No clock in the status bar** (#217). The screen only repaints when something changes and
  rests when left alone, so the clock was often wrong. The time is still kept for voice note
  names, the clock lock screen and special days.
- **A tidier SD card** (#217). With the tagged recordings off (the default), Keepsake no longer
  makes `recordings/`, `todos/`, `summaries/`, `files/` and `trash/` or writes `topics.json`, so
  a gifted card holds just books, photos and voice notes.
- **Clean-up** (#215, behaviour-neutral apart from the Topics fix under Fixed): CLAUDE.md rewritten for
  Keepsake (covers #10), docs brought in line with the code (guide statuses, user manual
  with the tagged recordings grouped as optional, creator manual, sleep and architecture docs,
  broken links), comments now say "tagged voice notes" for the `voice_notes` switch, unused
  touch-era and leftover functions removed, the select and network rows use the shared
  `FitLabelText` (#82), the host build's unused-parameter warnings fixed,
  and this `[Unreleased]` section has one Added / Changed / Fixed heading each.
- **Voice notes are off by default** (#193). Everything that belongs to them is hidden unless
  the setup file says `"voice_notes": true` (kept on the device; `false` hides them again): Home
  shows Books and Photos with reading greetings and no task bar, the mic and sticky-note icons
  are gone, Settings has no Todos or Topics, holding Record does nothing (a quick press is still
  Back), the introduction calls it the Back button, and the lock screen has no todo list.
- **The lock screen shows a photo by default** (#193); with no photos it shows the day and
  date, big and centred. The printed guide calls the Record button **Back** and drops the
  voice-note line.
- **Less battery while asleep** (#57). The sound chip and the speaker amp were powered the
  whole time; light sleep now switches both off and back on at wake (amp last, so no pop).
- **Light sleep after 10 minutes instead of 30**, or the Auto-lock time if that's longer (so a
  30-minute auto-lock still locks). Overnight on 1.39.0 the battery went from 25% to 11% in
  about 10 hours (roughly 20 mA asleep).
- **Display & sound: switches, not pickers** (#179). Two-choice settings flip in place:
  **Lock screen photo** (was "Lock screen shows: Todos / A photo") and **Button sounds** are
  on/off switch rows like the Wi-Fi page's; selecting one flips it, with no dialog.
- **Updates are checked once a month, not daily** (#173). Releases come about monthly, so the
  background check (Wi-Fi up, a TLS request to GitHub) now runs every 30 days
  (`CONFIG_KEEPSAKE_OTA_CHECK_INTERVAL_HOURS` 24 → 720; range 1-2160). Settings → About →
  Check for updates still checks at once.
- **Switched off means a blank screen** (#168). Shutting down now clears the e-paper to white
  with a full refresh before the power goes (`display_service::ClearForShutdown`), instead of
  freezing the lock screen (or, with the photo lock screen, a photo) on the panel. A white
  screen is also what an unpowered e-paper should be stored with. The lock screen's
  shutdown-frame variant is gone.
- **Home menu: reading first, and it never runs under the footer** (#162). The order is now
  Books, Photos, Follow up, Todos, Notes, Topics. When the rows don't all fit above the
  footer (a two-line greeting, the weather), the menu shows the rows around the selection,
  with a small arrow for the ones scrolled away. Badges now follow their item, not a slot.
- **No footer while reading** (#147). The reader hides the Home and mic icons (focus never
  reached Home, and Record tap / the menu already go back) and the text uses the space: the
  page indicator sits at the bottom edge. Holding Record still records.

- **Back always goes somewhere.** A quick Record (BOOT) tap still backs out of an open list
  or scroll view first; on a page with nothing open it now goes up a level (a Settings page,
  Network and Time included, to Settings, a topic's pages to the one before, everything else to Home) instead of doing
  nothing.
- The boot screen shows just the Keepsake logo. The Chroninkle and Followup credits stay on
  the About page and in the README.
- **Final flash layout, with room for crash dumps** (#39). The two app slots are 128 KB
  smaller (still almost 8 MB each) and the last 128 KB of flash keeps a core dump when
  the firmware crashes. **Flash this build over USB** (a full `idf.py flash`): OTA can't
  change the partition table.
- **Works fully without a Gemini key** (#44). With no key set, a recording is a
  playable voice note: its details page offers **Play** and reads "A voice note.
  Press Play to listen." instead of "No transcript available" or a Transcribe
  button; the "waiting to transcribe" badge never appears; topic pages drop
  **Summarize**; and the onboarding skips the "Summaries with Gemini" slide. With a
  key, everything works as before.
- **New fonts** (#19): the interface uses **Nunito**, a rounded, friendly face, and
  books are set in **Literata**, a typeface made for reading on screens, with real
  **bold** and *italic* in book text (italics showed as plain text before). Both are
  open-source (SIL OFL).
- **Rebranded to Keepsake** (user-facing only). The boot screen shows a
  Keepsake wordmark (a placeholder until the redesign's real logo) and credits
  "Chroninkle and" Followup/ALXV Labs. The About page credits both projects
  and the GPLv3. The onboarding welcome says Keepsake. The Wi-Fi setup hotspot
  is now `Keepsake-XXXXXX` and the setup portal is titled "Keepsake Setup".
  The device registers as `keepsake` on the router (DHCP hostname), and a
  freshly formatted SD card is labelled `KEEPSAKE`. Config symbols and
  internal names keep their Chroninkle names.

### Removed

- **Unused leftovers** (#233): nine Nunito cuts, three old introduction pictures, four old logos and 17
  icons (about 340 KB of the firmware), and unused parts of the setup portal (its script is 9 KB
  smaller). No screen changes.

### Fixed

- **No restart after waking from sleep** (#231). Light sleep left the power chip's interrupt
  level-triggered, so the first PWR tap or cable change after a wake flooded the processor with
  interrupts until the watchdog restarted the board. It's edge-triggered again after each sleep.
- **The day's card shows on unlock** (#229). Left on Home overnight, Keepsake unlocked on a special
  day without its card until Home was opened from another page.
- **No crash while restarting** (#229). Restarting (after an update, or `kst reboot`) with Wi-Fi
  connected stopped the radio, which looked like a lost connection; the reconnect then failed and
  aborted. Wi-Fi now stays down once a restart has begun.
- **The welcome note waits for the gift start** (#227). With `"show_intro": true` the note showed,
  and counted as seen, on the start that imports the setup file, so it was missing after the
  introduction. It's now kept for after the introduction, also when no Wi-Fi is saved (the
  "get online" card replaced it). A special day's card waits until the note is closed and Home
  shows again, instead of being skipped.
- **Weather right after Wi-Fi connects** (#225). The forecast waited for the weather timer's
  first 10-minute look, so Home had no weather for up to 10 minutes after a start-up or a wake.
  It now checks a few seconds after Wi-Fi connects.
- **A forgotten Wi-Fi network stays forgotten** (#223). Forgetting a saved network that wasn't the
  connected one worked until a restart, when it came back: an older single-network record still
  named it. Forgetting now clears that record too.
- **"You're up to date" before the first release** (#221). With no release published yet, GitHub
  answers 404 and Settings → About said "Couldn't reach the update server", which reads as
  broken. That now counts as up to date; a real network failure still says it couldn't reach it.
- **Alberta time** (#213). Alberta keeps UTC-6 all year now, but the board put America/Edmonton on Mountain
  Time (UTC-7 with daylight saving), an hour behind. There's a new "Alberta (Edmonton, Calgary)"
  time zone at UTC-6, and America/Edmonton, America/Calgary and Canada/Mountain map to it.
  `kst time` can also switch the time zone (`kst time 2026-12-19 22:58 America/Edmonton`).
- **Topics is back on Home with the tagged voice notes on** (#215). Voice notes (#207) made
  Home's menu seven rows, but the navigation still stopped at six, so Topics couldn't be
  selected. Unit-tested now.
- **Voice notes save before the clock is set** (#209). With no clock yet the time reads
  31 Dec 1969 locally west of UTC, which a note's file name couldn't hold, so every take ended
  in "Couldn't save it to the SD card". It's now named from UTC in that case.
- **A boot loop from decoding a book cover** (#203). Covers and photos were decoded on whichever
  task asked (the 8 KB UI and main tasks), and stb_image's PNG/zlib decoder needs more stack
  than that: it overflowed into nearby memory and the board hung in an interrupt-watchdog loop,
  playing the start-up sound each time, once Home's Continue reading card tried to show a book
  whose cover wasn't cached yet. Decoding now runs on one worker with a 24 KB stack
  (`big_stack`). Home's first paint at start-up also skips the card, so a book can't stop
  Keepsake from starting.
- **Back closes menus, lists and questions** (#201). A quick Back press used to do nothing while
  the reader menu, Contents, Go to, a book's choices or a question like "Shut down device?"
  was open; only Select got out. Back now closes a list without choosing (a choose-several
  list keeps its ticks), and answers a question with its first, safe choice (Cancel / Not now).
  The recording tag menu still needs an answer, and USB drive mode ignores Back.
- **Tapping PWR to lock no longer restarts Keepsake** (#199). The power key was handled on the
  power chip's interrupt task, whose 3 KB stack overflowed once locking started picking and
  decoding a photo (#193) or building the clock screen (#38). It now runs on the input task
  (8 KB) like every other button, and the sleep task, which also draws the lock screen
  (auto-lock, clock ticks, waking from light sleep), gets 8 KB instead of 4 KB.
- **A finished book no longer shows as "Continue reading" on Home** (#23).
- **No blank lock screen before the clock is set** (#45). With no photo and no clock yet (never
  online), the date lock screen now says "Hello!" and that the date appears once Wi-Fi is set up;
  long lines wrap. "WiFi" is spelled "Wi-Fi" on the Wi-Fi page and its empty list, like
  everywhere else.
- **Self-test charging line: no more "USB 0 mV, chip 386 C"** (#187). Both came from the
  PMIC's ADC giving no sample (a raw 0 decodes to 386 C). The check now reads the ADC
  registers directly, waits up to half a second for a first sample, shows "n/a" (with the ADC
  enable register) for a missing reading instead of a made-up number, says when the PMIC is
  limiting the USB input, and no longer warns on a temperature it doesn't have.
- **The setup hotspot no longer drains the battery** (#183). With no Wi-Fi saved, the
  `Keepsake-XXXXXX` hotspot stayed up forever and, as a sleep blocker, kept Keepsake awake
  with the radio on: about 170 mA, a 1500 mAh battery from 91% to 13% in 7 hours on the
  board. It now switches Wi-Fi off after 15 minutes with no phone joined (a phone still
  joined gets more time), so Keepsake can sleep. Settings → Network → Access Point, "Let's
  reconnect" and the onboarding phone setup start it again; a restart gives another 15 minutes.
- **Internal RAM back above the self-test floor** (#150). It was down to 24-27 KB free with
  a 7-8 KB largest block, too little for Wi-Fi + TLS. About 68 KB moves to PSRAM: the
  display's 48 KB underlay snapshot (`EXT_RAM_BSS_ATTR`; only the CPU copies it), and the
  stacks of the photo preparer (12 KB) and the sound task (8 KB), neither of which touches
  flash. The self-test's memory line also shows the lowest internal RAM since boot, and the
  firmware CI build keeps the map file, ELF and a per-component size report.
- **The USB serial port comes back after USB drive mode** (#181). Leaving drive mode
  uninstalled TinyUSB but left the S3's internal USB PHY routed to the OTG controller, so
  the console port (and flashing without download mode) was gone until a restart. Leaving
  drive mode now claims the PHY for USB-Serial-JTAG again (`usb_new_phy`), and releases it
  just before drive mode needs it.
- Home's "more above" arrow sat on the edge of the progress bar or banner when the menu
  scrolled (#162): the menu now leaves a little room above its rows for it.
- **Board tests from Windows** (#142). `keepsake_board.py` opens the port with DTR/RTS
  released (pyserial's defaults reset the ESP32-S3 over its USB, so every command rebooted the
  board), a garbled screenshot line fails the reply instead of crashing (and screenshots
  retry), and the test console yields after every screenshot data line (a full frame starved
  IDLE0 into the task watchdog when the host drained the port slowly).

- **A card put in while Keepsake is on is picked up** (#146). The board has no card-detect
  line, so the card was only mounted at boot. Opening Books, Photos or Settings → Storage now
  tries to mount it (`storage_service::MountIfNeeded`, at most every 5 s, never during USB
  drive mode or a format).

- **Reading progress can't be wiped by a failed read** (#144). Any failure to open
  `/books/.library` used to look like "no index yet", so the shelf rebuilt it from scratch and
  saved over everyone's progress (seen once on the board). Now a missing index is rebuilt but
  an unreadable one is left alone (the shelf shows file names until it reads again), the
  errno is logged, saves go to a temp file that's then swapped in, and one lock covers every
  read-modify-write of the index.
- **A book that can't be opened doesn't take over Continue reading** (#145). A locked or
  damaged EPUB still shows its friendly message, but it's no longer recorded as the book being
  read, and no position file is written for it.

- **Full-size phone photos open** (#143). The viewer chose its JPEG decoder by file size, so a
  12 MP phone photo of 1.5 MB went to the full-size decoder (4 MP cap) and showed "It's too
  big". It now reads the pixel size from the JPEG's frame header (`photo::JpegSize`, unit
  tested and fuzzed) and sends anything over the cap to the scaled ROM decoder.
- The update download's battery check (#40) took every board for "on USB power", because
  `power_input_valid` is always true; it now uses `usb_detected`.
- **No more double spaces in `.txt` books** (#90). Files saved on Windows (CRLF line
  endings), tabs and runs of spaces now show as single spaces; blank lines still start
  a new paragraph.
- **Notes saved while offline no longer get marked "couldn't start"** (#17). When
  Wi-Fi came back, the catch-up transcription could run before Gemini had finished
  signing in, which marked every waiting note as failed instead of leaving it to
  retry. It now waits for Gemini, and the catch-up holds the connection until it's
  done. With Wi-Fi on demand switched on, a new recording asks for the network
  straight away (the toast says "Saved. Transcribing soon") instead of waiting for
  the next sync.

## [1.0.0] - 2026-09-24

This is the last planned release before v2, a complete front-end rewrite
(dropping the current text-driven copy for a graphical, icon-based
interface — see `docs/todo.md`). 1.0 marks this as the stable baseline the
v1 UI settles on before that rewrite starts.

### Added

- A new **About** page under Settings, showing the installed firmware
  version and an acknowledgment of the original Followup project (by ALXV
  Labs) this device builds on.

### Changed

- Finished the in-repo Followup → Chroninkle rename: the ESP-IDF project
  name, the `CONFIG_FOLLOWUP_*` → `CONFIG_CHRONINKLE_*` Kconfig namespace
  (including the Wi-Fi setup hotspot's default name, now
  `Chroninkle-XXXXXX`), the `followup_task_config` → `chroninkle_task_config`
  FreeRTOS task table, remaining source comments/log strings/onboarding
  copy, the `webserver/` setup portal, and the internal docs. Only the
  GitHub repository name remains, tracked separately in `docs/todo.md`.
- Screen navigation now uses a quick partial refresh instead of the slow,
  flashy full-screen waveform for almost every transition. Only going to
  the Home screen and locking/shutting down still do a full refresh; the
  existing idle-deferred ghost-clear flush (`EpaperPanel::NeedsGhostingFlush`)
  keeps ghosting in check automatically as partials become far more
  frequent.

### Fixed

- The AXP2101's emergency 6-second PWR hold now explicitly forces
  power-off (`Axp2101Driver::setLongPressPowerOFF()`, register 0x22 bit 0)
  instead of relying on the chip's unverified factory default, which could
  have been "restart" instead of "power off" — silently breaking the
  documented "hardware escape even if firmware is wedged" guarantee.
  Also removed `Axp2101::SetButtonPowerOffRestarts()`, an unused and
  misleadingly-named wrapper (it actually toggled an unrelated PWROK
  pin-pull-low feature on register 0x10, not this one) that had led a
  previous investigation to the wrong fix.

## [0.6.1] - 2026-09-18

### Fixed

- Selecting a row in Todos or Notes no longer reboots the device. The
  `input_callbacks` dispatcher task ran every page callback on a 4096-byte
  stack, but page entry reads the recording archive off the SD card, and that
  FATFS/SDMMC call chain peaked at 4088 bytes — leaving no margin, so an
  interrupt arriving at depth overwrote the stack canary. FreeRTOS only checks
  that canary at a context switch, which is why the panic appeared on the next
  button press and looked like Select was at fault. The dispatcher stack is now
  8192 bytes, matching the other real-work tasks in the project.

### Added

- The boot log now reports `esp_reset_reason()`, so an unexpected reset is
  distinguishable from a deliberate restart without attaching a serial monitor
  at the right moment.

### Changed

- The boot splash now leads with the new **Chroninkle** name and mark, in a
  stacked lockup (`assets/logos/chroninkle-logo-stacked.png`,
  `EmbeddedLogoId::kChroninkleLogoStacked`), reflecting the project's rename
  from Followup. A horizontal lockup (`chroninkle-logo.png`) and an
  icon-only mark (`chroninkle-icon.png`) are generated alongside it for
  future use. The previous Folloup logo and the ALXV Labs logo it launched
  under move to a smaller "Based on" attribution line at the bottom of the
  same splash (75% of their old splash size) rather than disappearing
  (`display_service::DrawSplashScreen`). No other Followup branding changes
  yet — this is the first step of the rename.
- The Record button's quick tap is now a dedicated **Back** button instead of
  a second select/confirm button: it exits an entered list/scroll/control
  (`button_service::IsBackGesture`). The rocker-middle FN button is now the
  sole select/confirm control (`button_service::IsSelectButton`). Holding the
  rocker's down-tilt no longer exits an entered control either — that hold is
  freed up for continuous scrolling within one, reserved for later. Recording
  (press-and-hold the Record button) is unaffected. Updated the onboarding
  carousel's text and artwork (`assets/images/slide2.png`,
  `assets/images/slide3.png`) to match.

## [0.4.0] - 2026-09-13

### Added

- On-device `.txt` reader: a new "Books" item on the Home menu browses `.txt`
  files in a configurable SD card folder (`CONFIG_FOLLOWUP_TEXT_READER_FOLDER`,
  default `books`) and opens a paginated reading view. Each book remembers its
  last-read page position in a `<filename>.pos` sidecar next to it on the SD
  card. Page turns (UP/DOWN tilt) use a partial refresh; long-press DOWN
  returns to the book list.

## [0.3.1] - 2026-09-13

### Fixed

- Holding PWR to power the device back on after a manual shutdown sometimes
  didn't register on the first attempt. Shortened the AXP2101's PWRON
  power-on hold requirement from 1s to 512ms
  (`Axp2101::PowerKeyPressOnTime::k512Ms`), reducing how much uninterrupted
  contact a single press needs against physical key bounce. Confirmed
  reliable on-device across repeated shutdown/power-on cycles.

## [0.3.0] - 2026-09-11

### Changed

- Reordered the Home screen's main menu to Follow up, Todos, Notes, Topics
  (was Follow up, Topics, Notes, Todos).

## [0.2.0] - 2026-09-11

### Added

- Semantic versioning for the firmware: `version.txt` as the source of truth,
  a boot-time version log line, this changelog, and `docs/versioning.md`
  describing the workflow.

### Changed

- Baselined the starting version at 0.2.0 rather than 0.1.0, reflecting the
  substantial feature work already merged since this repo forked from
  `alxv2016/folloup-sticky` (topics, summarization, offline-transcription
  retry, settings redesign, and more — see `git log` for the full history).

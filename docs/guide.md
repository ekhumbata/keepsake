# Keepsake guide

The short version: what Keepsake does, how to use it, and how to work on it. For every screen in detail, see the
[user manual](user-manual.md), written for the person using it. For building, setting
up and gifting one (flashing, the SD card, every setup-file field, checking a board, releases, troubleshooting), see
the [creator's manual](creator-manual.md). The plan of record is [plan.md](plan.md).

**Status key:** ✅ works · 🚧 in progress · 📋 planned for the gift · 🎁 planned for after the gift (over-the-air
update) · 💤 later

## Features

### Books

| Feature | Status | What it is |
|---|---|---|
| Plain-text books (`.txt`) | ✅ | Reads `.txt` files from the SD card's `books` folder (UTF-8, UTF-16 or Latin-1, detected automatically) and remembers your page |
| EPUB books | 🚧 [#26](https://github.com/ekhumbata/keepsake/issues/26), [#28](https://github.com/ekhumbata/keepsake/issues/28) | Real e-books with chapters, headings, bold, lists; pages across chapters with progress (to be checked on the device). Pictures still to come |
| Reader with a book font | 🚧 [#28](https://github.com/ekhumbata/keepsake/issues/28) | Literata at three text sizes, chapter + % footer and a menu with Contents, bookmarks and Go to %, and hold-to-skip-chapter are in |
| Library with covers | 🚧 [#27](https://github.com/ekhumbata/keepsake/issues/27) | Titles, progress and "reading now" first are in, subfolders too, with a Continue reading card showing the cover; covers on every book still to come |
| Friendly file messages | ✅ [#29](https://github.com/ekhumbata/keepsake/issues/29) | Bookworm's "oops" card with a kind message for DRM-locked, PDF, Kindle and damaged files, never a crash; a PDF or Kindle file renamed to `.epub` is recognised from its contents |
| Add books and photos over USB | ✅ / 📋 [#30](https://github.com/ekhumbata/keepsake/issues/30) | USB drive mode works today from Settings → Storage; the plug-in prompt and "3 new books" toast are planned |
| Add books from a phone | 📋 [#32](https://github.com/ekhumbata/keepsake/issues/32) | Open "Add books", go to `keepsake.local` on the phone, upload or search |
| Free books (Project Gutenberg) | 📋 [#31](https://github.com/ekhumbata/keepsake/issues/31), [#33](https://github.com/ekhumbata/keepsake/issues/33) | Search and download public-domain books, from the phone or on the device |
| MOBI / AZW3 (DRM-free) | 📋 stretch [#34](https://github.com/ekhumbata/keepsake/issues/34) | Kindle-format files that aren't DRM-locked |
| FB2, HTML, comics (CBZ) | 🎁 [#59](https://github.com/ekhumbata/keepsake/issues/59) | More formats |
| Standard Ebooks, OPDS catalogs | 🎁 [#60](https://github.com/ekhumbata/keepsake/issues/60) | More free-book sources, and your own Calibre library |
| PDF | 💤 [#66](https://github.com/ekhumbata/keepsake/issues/66) | Via a converter on the phone/computer |

### Home, ambient and design

| Feature | Status | What it is |
|---|---|---|
| Lock screen: Photo / Clock / Date | 🚧 [#148](https://github.com/ekhumbata/keepsake/issues/148), [#38](https://github.com/ekhumbata/keepsake/issues/38) | Settings → Display & sound → **Lock screen** steps through **Photo** (the default since [#193](https://github.com/ekhumbata/keepsake/issues/193): a random photo from `photos` each time it locks), **Clock** (below) and **Date** (the day and date, big; before the clock is ever set, a hello and "the date comes with Wi-Fi", [#45](https://github.com/ekhumbata/keepsake/issues/45)). Photo with no photos shows the date (to be checked on the device) |
| Lock screen with todos | ✅ | With the tagged voice notes on: the Date lock screen adds your top pending todos |
| Photos | 🚧 [#136](https://github.com/ekhumbata/keepsake/issues/136) | Photos of the two of you, preloaded on the SD card (see "Preload photos") and added later by dropping them into `photos` over USB (unedited phone photos work too, #143). A Photos row on Home opens them full screen: the rocker flips through, oldest first; a press hides or shows the caption from the file name (to be checked on the device) |
| Books-first Home screen | 🚧 [#23](https://github.com/ekhumbata/keepsake/issues/23) | A Continue reading card (cover, title, % read) at the top of Home, selected on arrival, so one press opens your book where you left it (finished books don't show); then Books, Photos and Voice notes (to be checked on the device). Add books and Reminders entries still to come |
| Weather | 🚧 [#37](https://github.com/ekhumbata/keepsake/issues/37) | From Open-Meteo (no key), hourly, for the provisioning file's `weather_location` (a town, or "lat, lon"). Shows under Home's greeting ("8C, light rain"); offline it says "updated 2 h ago" and hides after 6 h (to be checked on the device) |
| Clock lock screen | 🚧 [#38](https://github.com/ekhumbata/keepsake/issues/38) | Settings → Display & sound → **Lock screen: Clock**: big clock, date, weather + high/low, indoor temperature/humidity, this month; repaints every 5 min while resting, "Good night" with a sleeping Mochi 23:00–07:00 (to be checked on the device; °F/24 h/night-hours settings still to come) |
| Indoor climate | 🚧 [#36](https://github.com/ekhumbata/keepsake/issues/36) | The board's SHTC3 temperature/humidity sensor, shown on the Clock lock screen (to be checked on the device) |
| Cute visual identity | 🚧 [#19](https://github.com/ekhumbata/keepsake/issues/19)–[#25](https://github.com/ekhumbata/keepsake/issues/25) | Rounded font (Nunito) and book font (Literata) are in; placeholder pixel Bookworm and Mochi mascots are in (`tools/draw_mascots.py`, final art to come); chunky icons, warm copy to come |
| Choose your own fonts | 🎁 [#104](https://github.com/ekhumbata/keepsake/issues/104) | Settings → Fonts: pick the interface and book fonts separately, from fonts copied onto the SD card (Quicksand included) |
| First-run introduction | 🚧 [#86](https://github.com/ekhumbata/keepsake/issues/86) | A hello by name, then Bookworm, Mochi, the buttons, power and Wi-Fi. Without Wi-Fi it offers the phone setup ("Let's get online"); the welcome note follows with both mascots (to be checked on the device and on an iPhone and an Android phone) |
| Personal touches | 🚧 [#85](https://github.com/ekhumbata/keepsake/issues/85) | Home greets by name; on special days (birthday, anniversary, first date, your own days, Christmas, New Year, Valentine's, Halloween) it says so and shows a card with a mascot once that day; the welcome message shows once. Values come from the provisioning file, never the repo. A birthday jingle is still to come |
| Keepsake branding | 🚧 [#9](https://github.com/ekhumbata/keepsake/issues/9) | Boot screen, About page, `Keepsake-XXXXXX` hotspot |

### Reminders, timers and notes

| Feature | Status | What it is |
|---|---|---|
| Simple voice notes | 🚧 [#207](https://github.com/ekhumbata/keepsake/issues/207) | Home → **Voice notes** (always there): **+ New note**, talk, press the rocker in to stop (up to 45 s); the note opens with Play/Stop, Delete and its transcript (with a Gemini key; "Transcribing..." until it arrives, nothing AI without one). Saved in `voice-notes` on the SD card (to be checked on the device) |
| Tagged voice notes off by default | 🚧 [#193](https://github.com/ekhumbata/keepsake/issues/193) | Everything else in this section is hidden unless the setup file says `"voice_notes": true`: Home shows Books, Photos and Voice notes, Settings has no Todos/Topics, holding Record does nothing (to be checked on the device) |
| Tagged voice notes | ✅ | Hold Record, speak, tag it; saved on the SD card as audio you can play back |
| Todos, follow-ups, topics | ✅ | Organize notes; pending todos show on the lock screen |
| Transcription + summaries (Gemini) | ✅ optional | Only with a Gemini key; without one, notes stay as playable audio |
| No-key polish | 🚧 [#44](https://github.com/ekhumbata/keepsake/issues/44) | Without a key: voice notes with Play, no AI wording, no "waiting" badges (to be checked on the device) |
| Google Calendar reminders | 🎁 [#132](https://github.com/ekhumbata/keepsake/issues/132) | Events from a Google Calendar (its secret iCal address) ring as reminders; two-way sync only if needed |
| Reminders (time picker) | 🎁 [#50](https://github.com/ekhumbata/keepsake/issues/50)–[#52](https://github.com/ekhumbata/keepsake/issues/52) | Presets or a time, a label or a short voice memo, rings even from sleep |
| Focus timers | 🎁 [#53](https://github.com/ekhumbata/keepsake/issues/53) | 5/15/25/50 minutes |
| Voice reminders (AI) | 💤 [#54](https://github.com/ekhumbata/keepsake/issues/54) | "Remind me tomorrow at 3 to call the dentist" (needs a key); not planned while the tagged voice notes are off |
| Recurring reminders | 💤 [#79](https://github.com/ekhumbata/keepsake/issues/79) | "Every Monday" |

### Power, setup and updates

| Feature | Status | What it is |
|---|---|---|
| Auto-sleep | ✅ | Screen rests after ~3 min, light sleep after ~10 min (or the Auto-lock time if longer); the sound chip and speaker amp are off while it sleeps ([#57](https://github.com/ekhumbata/keepsake/issues/57)) |
| Switches itself off | 🚧 [#81](https://github.com/ekhumbata/keepsake/issues/81) | On battery, left alone for 2 hours it switches off fully; the screen keeps what it showed; hold PWR 1 s to start (to be checked on the device) |
| Volume | 🚧 [#205](https://github.com/ekhumbata/keepsake/issues/205) | Settings → Display & sound → **Volume**: Low / Medium / High (the default, as loud as before); plays a sound at the new level (to be checked on the device) |
| Auto-lock | 🚧 [#190](https://github.com/ekhumbata/keepsake/issues/190) | Locks itself after 10 min left alone; Settings → Display & sound → **Auto-lock**: 5 / 10 / 30 min / Never (to be checked on the device) |
| Power management | 🚧 [#16](https://github.com/ekhumbata/keepsake/issues/16) | Slower CPU while idle (frequency scaling is in; to be measured on the device) |
| Wi-Fi only when needed | 🚧 [#17](https://github.com/ekhumbata/keepsake/issues/17) | Radio off by default; jobs batched; a new recording brings it up to transcribe straight away. Built, behind a menuconfig switch until it's checked on the board |
| Charging screen + low-battery nudges | 🚧 [#84](https://github.com/ekhumbata/keepsake/issues/84) | A Charging card with Mochi on plug-in (closes by itself); a gentle note at 20% and a sleepy-Mochi card at 10% and 5%; a smoothed battery percentage (to be checked on the device) |
| Power log | 🚧 [#5](https://github.com/ekhumbata/keepsake/issues/5) | `.keepsake/power.csv` on the SD card: battery and time in each sleep stage, every 15 min and around each sleep, for measuring the drain ([power.md](power.md)); the baseline is still to be recorded |
| Battery saver + profiles | 🎁 [#58](https://github.com/ekhumbata/keepsake/issues/58) | Always fresh / Balanced / Max battery |
| Wi-Fi setup hotspot | ✅ | `Keepsake-XXXXXX` hotspot + setup page; switches off after 15 min with no phone joined ([#183](https://github.com/ekhumbata/keepsake/issues/183)) |
| Provisioning file | 🚧 [#42](https://github.com/ekhumbata/keepsake/issues/42) | Drop a file on the SD card and it sets everything up, then deletes itself (to be checked on the device) |
| Several saved networks | 🚧 [#43](https://github.com/ekhumbata/keepsake/issues/43) | Up to 5, most recent first, moving on when one stops answering (to be checked on the device); a "Let's reconnect" card offers the setup hotspot when the password is rejected; Settings → Saved Wi-Fi lists them and forgets one |
| Over-the-air updates | 🚧 [#40](https://github.com/ekhumbata/keepsake/issues/40) | Checks the latest GitHub release once a month ([#173](https://github.com/ekhumbata/keepsake/issues/173); or Settings → About → Check for updates) and downloads a newer one in the background. It starts the next time the device sleeps. If it fails its health check it rolls back and isn't offered again. A "Keepsake updated" card says what's new (to be checked on the device) |
| Crash reports | 🚧 [#39](https://github.com/ekhumbata/keepsake/issues/39), [#41](https://github.com/ekhumbata/keepsake/issues/41) | A crash leaves a report and core dump on the SD card for Eric (to be checked on the device) |
| Works offline | 🚧 [#45](https://github.com/ekhumbata/keepsake/issues/45) | Everything but downloads, weather and AI works without Wi-Fi. Messages checked for plain words: updates say "Couldn't check: no Wi-Fi.", weather says how old it is then hides, and a lock screen with no clock yet says the date comes with Wi-Fi. The offline-day test on the device is still to do |

## Controls

There's no touchscreen: a rocker on the side, the **Record** button (called **Back** in the user manual and the
printed guide, since that's what a quick press does) and the **PWR** button.

| Control | What it does |
|---|---|
| Rocker up / down | Move the selection (hold to keep moving); in the reader, previous / next page |
| Rocker press | Select / confirm |
| Record, tap | Back: closes an open menu, list or question ([#201](https://github.com/ekhumbata/keepsake/issues/201)), otherwise up a level (to Home from most pages); stops a voice note that's recording |
| Record, hold | Record a tagged note (stops when you let go), only with the setup file's `"voice_notes": true` |
| PWR, tap | Lock / unlock |
| PWR, hold ~1 s | Shut down (asks first) |
| PWR, hold 6 s | Hard power-off, whatever is on screen |

## How to

### Set up Wi-Fi
- **Today:** with no saved Wi-Fi, Keepsake opens a hotspot named `Keepsake-XXXXXX` (no password) for 15 minutes (it stays
  up while a phone is joined; Settings → Network → Access Point turns it on again). Join it from a phone;
  the setup page opens by itself (or go to `http://192.168.4.1`). Pick your network and type the password. The time
  zone and an optional Gemini key can be set there too.
- Keepsake only works with **2.4 GHz** Wi-Fi (most routers have one). Work or hotel networks with a sign-in page won't
  work.
- **Or with a provisioning file** ([#42](https://github.com/ekhumbata/keepsake/issues/42)), which is how the gift is set up:
  see [Pre-load the setup](#pre-load-the-setup-provisioning-file).

### Pre-load the setup (provisioning file)
1. Copy [`provision.example.json`](../provision.example.json) **somewhere outside the repo** and fill it in: Wi-Fi
   networks, `timezone` (e.g. `Europe/London`), and optionally the friend's name, birthday (`MM-DD`), anniversary and
   first date (`MM-DD` or `YYYY-MM-DD`; with the year it counts them), your own words for those days' cards (`birthday_message`,
   `anniversary_message`, `first_date_message`), which `holidays` to celebrate, your own
   `special_days` (date, title, message), a welcome message, a note for Settings → About (`about_message`), a weather location and a Gemini key. Delete the lines
   you don't need.
2. Put it on the SD card as `.keepsake/provision.json` (the `.keepsake` folder is hidden on some computers).
3. Start Keepsake. It imports the file before Wi-Fi starts, shows **All set up!**, then **overwrites and deletes the
   file** so no passwords stay on the card.
4. If something in it is wrong, nothing is imported: Keepsake shows **The setup file has a problem** and writes
   `.keepsake/provision-problems.txt` next to it, listing each problem. Fix the file and restart.
- **Giving it as a gift:** add `"show_intro": true`. The start that imports the file goes straight to Home,
  so you can check everything; switch it off, and the next time it's switched on it shows the introduction and
  welcome note as if it were new (#161). Switching off during the introduction keeps it for next time.
- Never commit a filled-in copy (`provision.json` is in `.gitignore`).

### Add books and photos over USB
1. Plug Keepsake into a computer with a USB-C data cable (a charge-only cable shows no drive).
2. On Keepsake: **Settings → Storage → Enable OTG**. The SD card appears on the computer as a drive.
3. Copy `.epub` or `.txt` books into `books`, and `.jpg` / `.png` photos into `photos`.
4. **Eject the drive on the computer first**, then on Keepsake choose **Disable OTG mode**.
5. Open Books or Photos: the new files are there. (Checked on the board, 2026-11-17.)

The user manual has the same steps for the person using it:
[Copying books and photos from a computer](user-manual.md#copying-books-and-photos-from-a-computer).

### Add books from a phone
📋 Planned ([#32](https://github.com/ekhumbata/keepsake/issues/32)): open **Add books** on Keepsake, scan the QR code
(or go to `keepsake.local`), then upload a file or search for a free book.

### Find a free book
📋 Planned ([#31](https://github.com/ekhumbata/keepsake/issues/31), [#33](https://github.com/ekhumbata/keepsake/issues/33)):
**Find a book** on the device or the **Search** tab on the phone, then pick a result to download it.

### Read
- **Home → Continue reading** opens the book you're reading where you left it; or **Home → Books**, pick a book,
  then **Continue reading** or **Start from the beginning**.
- Rocker down = next page, up = previous page; in an EPUB, hold to skip a chapter. Your page is remembered.
- Press the rocker in for the menu: **Contents**, **Add bookmark** / **Bookmarks**, **Go to...** (0-100%),
  **Text size**, **Back to books** or **Close**. A quick Record press also goes back to the books.

### Record a voice note
1. Home → **Voice notes** → **+ New note**. Wait for the start sound and talk.
2. Press the rocker in (or tap **Record**) to stop; it stops itself at 45 s.
3. The note opens: **Play** to hear it, **Delete** to remove it. With a Gemini key and Wi-Fi the transcript
   appears under the buttons; without one it's just the recording.

### Record a tagged note (setup file's `"voice_notes": true`)
1. Hold **Record**, wait for the start sound, speak (up to 10 s), let go.
2. Listen to the playback, then tag it **Note**, **To-do**, **Idea** or **Topic** (or **Discard**).
3. With a Gemini key and Wi-Fi it gets transcribed; without one it stays as audio you can play from its details page.

### Set a reminder or timer
🎁 After the gift ([#52](https://github.com/ekhumbata/keepsake/issues/52),
[#53](https://github.com/ekhumbata/keepsake/issues/53)).

### Switch the lock screen to a clock
Settings → Display & sound → **Lock screen**, press until it says **Clock** ([#38](https://github.com/ekhumbata/keepsake/issues/38)).

### Battery
- Short PWR press locks and puts the screen to sleep right away; that's the easiest way to save battery.
- Forgot to? It locks itself after 10 minutes left alone (Settings → Display & sound → Auto-lock).
- 🎁 Battery profiles come after the gift ([#58](https://github.com/ekhumbata/keepsake/issues/58)).

### Charge and power off
- Charge with USB-C: a Charging card with Mochi appears, and the status bar shows the battery and a charging mark.
- Keepsake nudges at 20%, 10% and 5% battery, once each.
- Hold PWR ~1 s → **Shut down**: the screen clears to white, then it powers off (#168), even while plugged in.
- To switch on, hold PWR about 1 s (a tap isn't enough when it's off: the PMIC wants a 0.5 s press).

### Fix common problems
| Problem | Try this |
|---|---|
| Frozen or not responding | Hold PWR for 6 s, then hold PWR about 1 s to switch it back on |
| The SD card is missing on Keepsake | Settings → Storage → **Disable OTG mode** (USB drive mode keeps the card for the computer). A card put in while Keepsake is on is picked up when you open Books, Photos or Storage |
| Wi-Fi won't connect | Make sure the network is 2.4 GHz. In Settings → Network, pick it again and re-enter the password, or turn on **Access Point** and use the setup page |
| A book doesn't show up | It must be an `.epub` or `.txt` file inside `books` (subfolders up to 4 deep are fine), and its name mustn't start with a dot |
| Voice notes aren't transcribed | Expected without a Gemini key; they're saved as audio. With a key they wait for Wi-Fi |

## For Eric (development)

Full commands and conventions live in [`CLAUDE.md`](../CLAUDE.md); this is the cheat sheet.

| Task | Command / where |
|---|---|
| Build | `cd firmware && idf.py build` (ESP-IDF v5.5; release builds: see CLAUDE.md "Local test builds vs. release builds") |
| Flash + monitor | `cd firmware && idf.py -p <PORT> -b 460800 flash monitor` |
| Host unit tests | `cmake -S tests -B build/tests -G Ninja && cmake --build build/tests && ctest --test-dir build/tests` ([tests/README.md](../tests/README.md)) |
| CI | every PR builds the firmware (fails on warnings), runs tests + fuzzers and checks the web portal; firmware images are attached to the run |
| Regenerate images/logos/icons | `pip install -r tools/requirements.txt && python3 tools/generate_epaper_project_assets.py` ([asset-generation.md](asset-generation.md)) |
| Regenerate fonts | `python3 tools/generate_epaper_fonts.py --output … <font.ttf:symbol:size>…` (command in [asset-generation.md](asset-generation.md)) |
| Setup portal (web) | `cd web && npm ci && npm run build`, then copy `dist/index.*` to `firmware/components/services/wifi_service/portal/` |
| Cut a release / OTA | Bump `firmware/version.txt` (and CHANGELOG), write one friendly line in `firmware/whats_new.txt` (the "Keepsake updated" card), merge, then `git tag vX.Y.Z && git push origin vX.Y.Z`. The `release` workflow builds and publishes the images and `latest.json`, and devices pick it up within a month (their monthly check), or at once from Settings → About → Check for updates. `vX.Y.Z-rc1` makes a prerelease that devices ignore. Rehearse on a board with `run_board_tests.py --ota` ([#40](https://github.com/ekhumbata/keepsake/issues/40)) |
| Preload photos (#136) | `python3 tools/photos/prepare_photos.py <your photos folder> <SD card>/photos` (needs Pillow; `pillow-heif` for iPhone HEIC). It turns them upright, makes them 960 px baseline JPEGs, and names them "2019-05-20 First date.jpg" (date from the name or the photo, title from the name). Keepsake shows them oldest first with that caption; rename to change either. **Never commit them** (the repo is public; the tool refuses to write inside it) |
| Read crash logs | After a crash, the next boot writes `/.keepsake/crash/crash-NNN.txt` on the SD card (reset reason, crashed task, backtrace, the last ~8 KB of log) and `crash-NNN.elf` (the core dump). Copy them off over USB; decode with `idf.py coredump-info -c crash-NNN.elf` against the matching build. The last 10 are kept ([#41](https://github.com/ekhumbata/keepsake/issues/41)) |
| Test a plugged-in board | `python3 tools/board/run_board_tests.py` (self-test, screenshots, UI tour; `--flash`, `--interactive`, `--destructive`): [board-tests.md](board-tests.md) |
| Printed guide for the gift (#46) | [`docs/print/keepsake-guide.pdf`](print/keepsake-guide.pdf): one US Letter sheet, print double-sided (**flip on short edge**, actual size), fold in half. Edit `tools/print/guide.html`, rebuild with `python3 tools/print/build_guide.py` (needs Node + Playwright). Keep it to what works today |
| What's next on the board | issues labelled [`hardware`](https://github.com/ekhumbata/keepsake/issues?q=is%3Aopen+label%3Ahardware) and PRs labelled `needs-device-test` |

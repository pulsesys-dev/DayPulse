# DayPulse

DayPulse puts your bin night, the next public holiday and Queensland school terms on a Guition JC4827W543 4.3" screen. It works on both the **C** (capacitive) and **R** (resistive) boards, in portrait or landscape.

Firmware **b1.3.0** (beta). It compiles cleanly and the screens were checked in a desktop preview, but it **hasn't been run on real hardware yet**.

## What's on the screen

The **clock** is the main screen: big time with seconds, the date, and chips for today's or the next holiday, the school term and any running timer. The bin reminder only takes over when it's due: on bin night, and when it's time to bring them in. The clock moves aside and the reminder panel appears next to it. On every other page the top bar shows a pulsing **BIN NIGHT** (or **BINS IN**) badge while it's due, and a badge for a running timer. Tap a badge to jump to it.

Tap the clock to open the **timer**.

**Timer page:** presets (1, 3, 5, 10, 15, 30 min, 1 h), -1 min / +1 min / +10 s, Reset and Start/Pause. When it runs out, the screen slowly flashes amber and the tune plays on repeat until you tap (*Stop*, or *+1 min*). It gives up after 5 minutes. Tunes: Chime, Westminster, Ode to Joy, Arcade and Beeps, picked on the Settings page or the web page along with the volume. You can also start and stop timers from the web page.

**Sound** needs a small speaker (4-8 ohm) plugged into the board's 2-pin speaker socket (P7, JST 1.25 mm). The board has an NS4168 amplifier on GPIO 42/2/41. A chime also plays when bin night starts (can be turned off on the web page).

Pages, in swipe order: Clock, Overview (bin countdown, holiday, school), Calendar, Coming up, Timer, Device, Settings.

### Overview, calendar and the rest


| Page | Shows |
|---|---|
| **Home** | Countdown to bin night (the evening before collection) with the bins going out. Bin night turns the panel amber and pulses until you tap it. Below it: the next public holiday, and the school term and week (or "School holidays, back Wed 27 Jan"). |
| **Calendar** | A month view. Public holidays are red circles, school holidays are blue bands, and bin days are coloured dots (red general, yellow recycling, green). Tap a day for details. Use the arrows or swipe up/down to change month, and tap the month name to jump back to today. |
| **Coming up** | The next bin collections, public holidays, and term starts and ends, with "in 3 days"-style countdowns. |
| **Device** | Wi-Fi network, signal strength, the **IP address**, and a **QR code** that opens the settings page on your phone. Also shows the firmware version, touch type, uptime and the sync status of each data source. Tap the Wi-Fi status in the top bar to jump here. |
| **Settings** | Tap a row to change it: message style, screen orientation, brightness, night dimming, 12/24-hour clock, green bin, bin night start time, bring-in reminder and Ekka. Sync now, touch calibrate/flip, and Restart (hold). |

The top bar shows the Wi-Fi status: signal bars and network name, "No Wi-Fi" in red, or "Hotspot on" while the setup hotspot is running.

**Message style** (on the device or the web page): **Classic** has no jokes. **Funny** (the default) and **Vulgar** swap in jokes between the useful info, matched to the situation: days away, tomorrow, final hours, green or recycling week, bin night, late night, past midnight, bins out and bring them in. Tapping the panel gets a reply too. Vulgar swears at you, so it's not for the kids' room.

Swipe left or right, or tap the page dots, to change pages. Tapping the holiday card opens *Coming up*, and tapping the school card opens the calendar. After a minute idle, the screen goes back to Home (you can change this).

**Bins:** tap when the bins are out ("Bins out. Legend."). From noon on collection day it asks you to bring them in, and you tap again when you have. Hold the panel to undo. You can also tap the panel the night before bin night if the bins go out early.

## Where the data comes from (synced over Wi-Fi)

| Data | Source | When |
|---|---|---|
| Bin days | City of Gold Coast "Find my bin day" lookup for your address | Every 6 h |
| Public holidays | qld.gov.au/recreation/travel/holidays/public | Weekly |
| Gold Coast Show holiday | qld.gov.au/recreation/travel/holidays/show (filtered to your show-holiday area) | Weekly |
| School terms | education.qld.gov.au term-dates (this year) and future-dates (the next 3 years) | Weekly |

All of it is cached on the board, so it starts instantly and keeps counting when the internet is down. Bin dates roll forward by themselves: general waste weekly, and recycling and green fortnightly.

The firmware also has built-in copies of the 2026–2029 holidays, terms and the Gold Coast Show days (Fri 28 Aug 2026, Fri 27 Aug 2027). It uses these until the first sync and whenever a page can't be read.

The Ekka (Brisbane only) and Christmas Eve 6pm–midnight holidays can each be turned on or off.

For a council other than Gold Coast, choose **Manual** on the settings page. Then enter your collection day and one recycling date (and optionally a green date).

## Updates over Wi-Fi from GitHub

DayPulse checks this repo's latest release at start-up and once a day. When a newer version is out, it shows an **Update available** box: **Update now** downloads and installs it (settings are kept), **Ignore this version** skips it until the next one, and tapping outside asks again later from *Settings > Firmware*. You can also check and install from the web page (*Updates from GitHub*), and turn the daily check off there.

**Publishing a new version:** bump `DP_VERSION` in `DayPulse/config.h` (e.g. `b1.3.1`), commit, then push a tag with the same name:

```
git tag b1.3.1 && git push origin b1.3.1
```

Or, on github.com: **Releases > Draft a new release**, type the new tag (e.g. `b1.3.1`), target `main`, and **Publish**. Either way, GitHub Actions builds the firmware and publishes a release with `DayPulse-app.bin` (what the boards download), `DayPulse-full.bin` and `DayPulse-Flasher.html`. Releases mustn't be marked *pre-release*, because the boards only see the latest full release.

## Installing (no software needed)

Download **DayPulse-Flasher.html** from the latest release on the Releases page.


1. Open **DayPulse-Flasher.html** in Chrome or Edge, on a Mac or a PC.
2. **Connect**: choose the board's USB port.
3. **Install**: installs DayPulse. The first install takes about a minute.
4. **Set up**: enter your Wi-Fi, address and orientation, then click **Send to DayPulse**.

Connect works on its own, so you can come back just to change Wi-Fi or settings, recalibrate touch, or read the device log.

**Without the flasher:** a new board starts a `DayPulse-XXXX` hotspot. Join it, the setup page opens (or go to 192.168.4.1), and you pick your Wi-Fi and enter your address. The board also starts this hotspot if it can't reach its saved Wi-Fi for 90 seconds.

**Resistive (R) boards:** touch calibration runs on the first start (tap 3 crosses). To redo it, hold a finger on the screen while it powers up, use the flasher's *Recalibrate touch* button, or use the button on the settings page.

## Settings page

Open the **Device** page on the screen (swipe, or tap the Wi-Fi bars in the top bar). Then scan the QR code or type the IP address shown there. `http://daypulse.local` works on Macs and iPhones and on most PCs. Windows can also use `http://daypulse/`. Android often can't open `.local` names, so use the IP or the QR code there.

From the settings page you can:
- See status (next bins, last syncs and any errors), sync now, or mark bins out or in.
- Change the bin source, address, green bin, bin-night time and bring-in reminder.
- Set the show-holiday area, Ekka and Christmas Eve.
- Change orientation, brightness, night dimming hours and level, the return-to-home timer, 24-hour clock, invert colours and touch flipping.
- Change Wi-Fi, rename the device, change the time zone, or restart.
- **Updates:** install the latest GitHub release, or upload a `DayPulse-app.bin` yourself (*Manual firmware update*). Settings and cached data are kept.

Your phone or computer must be on the same Wi-Fi as DayPulse. Guest networks and some mesh "client isolation" settings block it.

## Building it yourself

**PlatformIO:** open this folder and run `pio run -t upload`. The libraries download automatically: GFX Library for Arduino 1.5.0 and ArduinoJson 7.2.1.

**Arduino IDE** (ESP32 core 3.1.x): open `DayPulse/DayPulse.ino` and install the two libraries above. Then set:
- Board: *ESP32S3 Dev Module*
- Flash Size: *4MB*
- PSRAM: *OPI PSRAM*
- Partition Scheme: *Custom*, with `partitions.csv` copied into the sketch folder (or *Minimal SPIFFS*, which also allows Wi-Fi updates)

| File | Job |
|---|---|
| `DayPulse.ino` | Start-up, main loop, gestures, page slides, brightness, calibration |
| `board.*` | NV3041A display (QSPI), rotation, backlight, GT911 / XPT2046 touch with auto-detection |
| `ui.*` | All the screens. `gfx.*` is a small anti-aliased drawing library, and `fonts.h` holds Barlow (OFL) |
| `model.*` | Dates, the bin-night state machine, holiday and school-term logic |
| `parse.*` | Streaming readers for the council, holiday and school pages |
| `net.*` | Wi-Fi, hotspot setup, settings page and API, syncing, firmware upload, USB setup (Improv) |
| `tools/` | Tests (`test/`), screen preview (`preview/`), font and web-page generators, flasher builder |

`config.h` holds the pins, sync intervals and hotspot password.

To run the logic tests on a PC:

```
g++ -std=c++17 -o t tools/test/test_host.cpp DayPulse/model.cpp DayPulse/parse.cpp && ./t
```

## Troubleshooting

| Problem | Fix |
|---|---|
| Taps land in the wrong place (C board) | Settings page: *Flip touch left/right* or *up/down*. |
| Taps are off (R board) | Recalibrate (see above). |
| Black shows as white | Settings page: *Invert colours*. |
| "Address not found" | Type it the way the council's Find my bin day page shows it, e.g. `50 Millaroo Dr Helensvale`. |
| Holiday or term sync error | The government page layout may have changed. DayPulse keeps using its built-in and cached dates; send me the device log. |
| Flasher can't talk to the chip | Hold **BOOT**, tap **RST**, release BOOT, then click Install again. On a Mac, try another cable (many are charge-only). |

## Licences

Fonts: Barlow and Barlow Condensed, SIL Open Font Licence 1.1 (`tools/fonts/OFL.txt`). QR codes: Project Nayuki QR Code generator (MIT, `DayPulse/qrcodegen.*`). Data: City of Gold Coast, qld.gov.au and education.qld.gov.au.

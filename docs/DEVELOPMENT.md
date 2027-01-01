# BuoyWatch build and development

[User guide](../README.md) · [Install the firmware](#install-the-firmware) · [Network requirements](#network-requirements) · [Touch tests](#simulate-touch-on-the-esp32) · [Host checks](#run-host-checks) · [Regenerate assets](#regenerate-assets)

## Install the firmware

Open [`JC4827W543-buoy-watch.ino`](../JC4827W543-buoy-watch.ino) in Arduino Maker Workshop. Choose the [profile](../sketch.yaml) for the model printed on your board. Both models use the same ESP32-S3 USB identifier, so a port name alone cannot identify the touchscreen.

| Board | Touch controller | Normal build | USB test build |
| --- | --- | --- | --- |
| JC4827W543C | Capacitive GT911 | `buoy-watch` (default) | `buoy-watch-dev` |
| JC4827W543R | Resistive XPT2046 | `buoy-watch-resistive` | `buoy-watch-resistive-dev` |

Select the board’s actual port, compile and upload. The C profiles retain COM8. The R profiles leave the port unassigned. All four use 115200 baud. On the R model, follow the [calibration instructions](../README.md#resistive-touch) if the targets are offset.

- **Board** — ESP32-S3, 4 MB flash, Huge APP partition, 8 MB OPI PSRAM and USB CDC at boot.
- **Display** — NV3041A on QSPI, CS 45, clock 47, D0–D3 on 21, 48, 40, 39 and backlight on GPIO 1.
- **Capacitive touch** — GT911, SDA 8, SCL 4, INT 3 and reset 38.
- **Resistive touch** — The R profiles define `BUOYWATCH_RESISTIVE=1`. The [XPT2046 wiring](https://github.com/profi-max/JC4827W543_4.3inch_ESP32S3_board#arduino-example-3_3-3_tft-lvgl-widgets) uses HSPI with SCK 12, MISO 13, MOSI 11 and CS 38. The driver holds microSD CS 10 high and polls every 5 ms without an interrupt. The LCD retains its separate QSPI bus.
- **Speaker** — P7 speaker output. The onboard mono amplifier receives I²S audio on BCLK 42, WS 2 and data 41. See the [board audio example](https://github.com/pschatzmann/arduino-audio-tools/blob/main/examples/examples-custom-boards/esp32-s3-480x272-guition-capacitive-touch-lcd-display/audio-out/audio-out.ino) and [NS4168 timing table on pages 8–9](https://www.chipsourcetek.com/Uploads/file/NS4168.pdf#page=8).
- **Dependencies** — Arduino-ESP32 3.3.12, GFX Library for Arduino 1.7.0 and JPEGDEC 1.8.4. The C profiles use TAMC_GT911 1.0.2. The R profiles use XPT2046_Touchscreen 1.4.0. See [touch notices](TOUCH-LICENSES.md).

The R driver uses rotation 1 and starts with the measurements from [ChassaB’s resistive adaptation](https://github.com/thelastoutpostworkshop/JC4827W543_AnimatedGIF/issues/5#issuecomment-4910543809). Raw Y maps from 3775 to 300 across the screen and raw X maps from 3880 to 255 down the screen. A press through reset for at least 700 ms starts four-point calibration. The saved map lives under `buoywatch/xpt-cal1` in NVS, separate from user preferences. Two consistent samples start a touch. The driver takes the median during a drag and tolerates one missing sample before releasing.

After uploading, follow the [Wi-Fi setup instructions](../README.md#wi-fi-setup) to connect the display.

## Network requirements

Allow NTP for clock synchronization and HTTPS to `www.ndbc.noaa.gov` for buoy data and `www.nhc.noaa.gov` for active tropical systems. The setup form uses HTTP on the password-protected temporary network. The board stores working credentials locally and never prints them to serial. It checks saved BuoyWatch credentials first, then optional `WIFI_SSID` and `WIFI_PASSWORD` definitions in an untracked `arduino_secrets.h` beside the sketch, then the ESP32’s saved station settings.

## Local web dashboard

On the home Wi-Fi, **Explore → Web** shows the board's current HTTP address and QR code. Port 8080 serves two read-only routes. `GET /` returns the page compiled from `DashboardUI.h` and `GET /data` returns the selected region's current observations and a worldwide daily report. The dashboard runs on the station interface and stops during Wi-Fi setup or when switched off. The separate setup form remains on port 80.

`Dashboard.cpp` runs a web worker with its own snapshot and response buffer in PSRAM. A short lock protects the copy. The worker handles serialization and socket I/O after releasing the lock. `DashboardData.h` defines the published fields and JSON encoding. The browser checks every 30 seconds, or every ten seconds after losing contact. Check the serial log for `[Dashboard]` and a nonzero QR size. Visit the address from another device on the LAN and compare station counts for the selected region.

## Simulate touch on the ESP32

Build and upload the matching **USB test build** from the table above to expose the Arduino Maker Workshop v1 test named `touch`. Both normal builds omit this USB test interface.

1. In Maker Workshop, enable **Allow Firmware Tests** in User settings for the test session.
2. Discover the tests on the uploaded board at 115200 baud. Use the firmware and build IDs it announces.
3. Run **touch** with no parameters and allow 60 seconds for discovery and testing. Disable the setting again after testing if desired.

On the C model the test injects GT911 reports. On the R model it simulates raw XPT2046 coordinates and pressure using the default calibration, then runs them through the resistive filter. Both paths exercise the same gesture handler as the physical panel. It exercises tabs, swipes, map layers, station lists, favorites and pins, search and comparison, home coordinates, compass, histories, camera slideshows, storm tools, settings, diagnostics, wake gestures, volume boundaries, intro replay and skip, the About page, Wi-Fi setup, cinematic overlays, spinning and dragging the globe, the daily report, web sharing controls and alert quiet hours. When the board has a dashboard address, the test also compares the rendered QR modules and border against the generated code. A synthetic advisory exercises the storm detail page when the fixture runs. The number of checks depends on the available data. It uses a separate framebuffer and intercepts actions that would write settings, play sound, make requests or change Wi-Fi.

Results include checks, failures and live wave availability. The C model reports `gt911_detected` after a product ID check. The R model reports `xpt2046_initialized` when SPI and the polling task start. The XPT2046 library does not read a chip ID. Verify the physical panel in **Settings → More → System → Touch accuracy**. The `globe_render_us` measurement times one warmed-up globe frame in memory. It excludes the LCD transfer. A test fixture fills gaps in current data. Test orientation and sensitivity on the physical panel.

For an online check, leave the board on the dashboard and run **touch** with `{"liveMedia":true}` and a 150-second timeout. This also opens the first NOAA camera, downloads and pans its panorama, then loads that station's history and draws all four charts. The test reports the image width and number of history points. It can fail if NOAA has no current picture or readings. Opening a different page interrupts the online part of the test.

## Run host checks

Run the tests from the repository root with a C++11 compiler. The first group covers parsing, rankings, regions, records, alerts, settings migration, search, station comparison, offline storage, lunar phases, sea conditions and framebuffer bounds.

```sh
g++ -std=c++11 -Wall -Wextra tests/test_buoy.cpp -o /tmp/buoy-tests
/tmp/buoy-tests
g++ -std=c++11 -Wall -Wextra tests/test_timeline.cpp -o /tmp/buoy-timeline
/tmp/buoy-timeline
for suite in watch tools feed audio daily dashboard globe resistive
do
  g++ -std=c++11 -Wall -Wextra "tests/test_$suite.cpp" -o "/tmp/buoy-$suite"
  "/tmp/buoy-$suite"
done
g++ -std=c++11 -Wall -Wextra tests/test_intro.cpp Screen.cpp Ocean.cpp -o /tmp/buoy-intro
/tmp/buoy-intro
g++ -std=c++11 -Wall -Wextra tests/test_ocean.cpp Ocean.cpp -o /tmp/buoy-ocean
/tmp/buoy-ocean
```

For the additional NHC JSON tests, install the cJSON development headers and library on the host. The firmware uses the copy bundled with the ESP32 core.

```sh
g++ -std=c++11 -Wall -Wextra -DBUOY_TEST_CJSON tests/test_feed.cpp $(pkg-config --cflags --libs libcjson) -o /tmp/buoy-nhc
/tmp/buoy-nhc
```

The optional arguments to `/tmp/buoy-nhc` are two saved NHC responses in order, one with active storms and one with an empty list. The built-in cases also cover an invalid or incomplete response and retention of the previous list. For a sanitizer run on Linux, add `-O1 -g -fsanitize=address,undefined,float-cast-overflow -no-pie` to the compile commands.

To check real data and produce sample screens, download the two public files into a temporary directory and pass the matching Unix timestamp.

```sh
g++ -std=c++11 tests/preview.cpp Screen.cpp Ocean.cpp -o /tmp/buoy-preview
g++ -std=c++11 -DBUOYWATCH_RESISTIVE=1 tests/preview.cpp Screen.cpp Ocean.cpp -o /tmp/buoy-preview-r
cd "$(mktemp -d)"
curl -fsS https://www.ndbc.noaa.gov/activestations.xml -o stations.xml
curl -fsS https://www.ndbc.noaa.gov/data/latest_obs/latest_obs.txt -o latest.txt
now=$(date +%s)
/tmp/buoy-tests stations.xml latest.txt "$now"
/tmp/buoy-preview stations.xml latest.txt "$now"
mkdir -p resistive
(cd resistive && /tmp/buoy-preview-r ../stations.xml ../latest.txt "$now")
```

The preview runs the touch sequence on a fixture and the supplied reports, then runs 2,500 additional deterministic taps and redraws. It writes 480 × 272 PPM files. Files prefixed with `demo-` show synthetic storm and trend data. Nearby uses sample coordinates and device statistics are placeholders on the host. To include a chart, use the station ID from the row beginning with `0` in the test output. Replace `44097` below with that ID.

```sh
id=44097
curl -fsS "https://www.ndbc.noaa.gov/data/realtime2/$id.txt" -o history.txt
curl -fsS https://www.ndbc.noaa.gov/kml/buoycams_as_kml.php -o cameras.kml
/tmp/buoy-preview stations.xml latest.txt "$now" history.txt cameras.kml
```

To test the web UI offline, run these commands from the repository root with the matching station files and timestamp. The first command writes a sample response using the same code as the board. The Python script uses an isolated Chrome or Chromium profile and checks rankings, units, search, paging, details, disconnection and four screen widths. Pass `--browser` the executable path if needed.

```sh
/tmp/buoy-dashboard /path/to/stations.xml /path/to/latest.txt "$now" /tmp/buoy.json
python tools/check_dashboard.py /tmp/buoy.json --browser chromium --screenshot /tmp/dashboard.png
```

## Data and storage

- `Feed.cpp` downloads public files over HTTPS on a worker task. The main task uses a copied directory, and a dedicated touch task keeps sampling while the display is drawing. Timeline and camera requests use the same worker queue.
- `Options.h` restores settings versions 1 through 7. New settings use the `settings-v7` key in the `buoywatch` namespace. Home coordinates are local to the device.
- `obs-v1` stores a compact 17-row snapshot. Cache writes are spaced by at least three hours and skipped when NVS space is low. The worker keeps a more recent copy in RAM. Cached rows do not seed the live history.
- `log-v1` stores three worldwide extremes, four regional alert states and the last 16 crossings. The main task writes changed records after a short delay. Test views do not write these keys.
- `Daily.h` collects distinct, live observations into 1,440 minute slots in PSRAM. Reports use observation times for expiry. The daily summary is updated before the persistent logbook so new records can be marked. A restart clears the rolling window.
- `Globe.h` shares one orthographic projection between rendering and hit testing. `GlobeUI.h` draws the coastlines from the same land layer as the map. Automatic rotation and full-screen ocean redraws pause during touch.
- `WatchData.h` defines the hourly signal thresholds and ranking. `Stations.h` contains geographic windows. Neither the regional windows nor the observation heuristics are official hazard classifications.

For a hardware check, wait for live data, then restart and look for `[Cache] restored` before downloads finish. Confirm the dashboard moves from saved readings to live data. In **Settings → More → System** check the actual Wi-Fi signal, tap all five targets and cycle the LCD colors. To test backlight behavior set a 30-second sleep delay, leave AUTO enabled, let the screen turn off and tap a tab once. The tap should wake the screen without selecting the tab. Restore your normal sleep setting afterwards.

## Startup and speaker

`IntroUI.h` uses elapsed milliseconds for the scene and the four beacon pulses. The animation lasts 3,800 ms while touch, Wi-Fi and data updates continue. The first press exits the intro, requests a short fade and consumes the contact through release. The speaker worker sends 48 kHz signed 16-bit PCM to both I²S slots. It uses a gain table, five-millisecond fades and zero-filled DMA buffers when idle. A speaker initialization failure leaves the display usable.

The alert worker synthesizes five short effects at the same sample rate. `AlertAudio.h` filters repeated downloads and new limit settings, checks freshness and consumes events during local quiet hours. A new hurricane ID can trigger one sound after the initial successful NHC update. The last 16 IDs stay in memory until restart. In **Sound → Alert sounds**, cycle through all five previews. The serial output gives a cue bitmask of 1 for waves, 2 for wind, 4 for low pressure, 8 for warm water and 16 for a hurricane.

For a device check, capture startup at 115200 baud. Look for `[Speaker] Ready` followed by `[Speaker] Completed 182400 samples` when the intro is enabled and volume is above zero. **Test sound** in the Sound tab plays the same clip. Serial messages confirm output to I²S. Verify the actual loudness with the connected speaker.

The portable intro test checks every 30 fps preview frame, timeouts, mute, all four QR themes and touch handling. Give it a filename to export raw frames. The video in the user guide includes the first dashboard view and uses the 48 kHz mono chime before the board's volume adjustment. The actual frame rate depends on the display.

## Regenerate assets

The startup assets are compiled into the firmware. The build does not require a network request for the portrait, QR code or sound. To replace them, use the following commands from the project root. The packer requires FFmpeg, a 3.8-second input sound and a square WebP portrait with alpha. The QR generator uses NumPy and OpenCV.

```sh
curl -fsS https://thelastoutpostworkshop.github.io/portrait.webp -o /tmp/workshop.webp
python tools/make_intro.py chime.wav /tmp/workshop.webp
python tools/make_qr.py
```

`Chime.h` contains the complete mono sample array. `Portrait.h` contains the RGB565 portrait and its four-bit opacity map. `MakerQR.h` stores the 37 × 37 QR modules. The renderer uses four pixels per module and a four-module white border. Verify the rendered screen with `python tools/check_about.py /path/to/about.ppm` from the repository root.

The firmware includes the generated assets. To rebuild them, install Pillow and put `DejaVuSans.ttf`, `DejaVuSans-Bold.ttf` and [Natural Earth 1:110m land](https://raw.githubusercontent.com/nvkelso/natural-earth-vector/master/geojson/ne_110m_land.geojson) saved as `land.geojson` in one directory. Run both commands from the repository root.

```sh
python tools/make_assets.py INPUT_DIRECTORY
python tools/make_map.py INPUT_DIRECTORY/land.geojson
```

`Assets.h` contains the fonts and a 224 × 112 overview. `Land.h` stores the 4096 × 2048 zoomable land layer as scanlines. Natural Earth supplies the public-domain land mask. See the [DejaVu license](../FONT-LICENSE.txt) for font terms.

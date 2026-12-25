# BuoyWatch

BuoyWatch turns a **JC4827W543C** into a 480 × 272 ocean monitor. Find the biggest waves, explore reporting buoys on a map, save favorite stations and see how conditions changed over the past day. The board reads public NOAA files over Wi-Fi without an API key.

| Highest waves | Interactive map |
| --- | --- |
| ![Wave report and location](docs/waves.png) | ![Reporting stations on the world map](docs/map.png) |
| **Ocean scene** | **24-hour history** |
| ![Animated buoy scene](docs/scene.png) | ![Station history chart](docs/trend.png) |

These examples use the firmware's drawing code. The board downloads its own observations.

## Build and connect

Open `JC4827W543-buoy-watch.ino` in Arduino Maker Workshop, select the **buoy-watch** profile and confirm the serial port before uploading. The profiles in [sketch.yaml](sketch.yaml) use COM8 and 115200 baud.

- **Board** — ESP32-S3, 4 MB flash, Huge APP partition, 8 MB OPI PSRAM and USB CDC at boot.
- **Display** — NV3041A on QSPI, CS 45, clock 47, D0–D3 on 21, 48, 40, 39 and backlight on GPIO 1.
- **Capacitive touch** — GT911, SDA 8, SCL 4, INT 3 and reset 38.
- **Dependencies** — Arduino-ESP32 3.3.12, GFX Library for Arduino 1.7.0, TAMC_GT911 1.0.2 and JPEGDEC 1.8.4.

### Wi-Fi setup

1. The board tries its saved network first. If none is configured, join **BuoyWatch-XXXX** from a phone or computer using the **eight-digit password** on the display. Forget an older saved password if necessary. Stay connected even if your device reports no internet.
2. Open [http://192.168.4.1](http://192.168.4.1) and enter your 2.4 GHz network name and password. **Show password** reveals only what you just typed. The form hides it again on submission.
3. The temporary network closes on success, cancellation or after ten minutes. The setup code survives a restart during setup and expires when setup ends. Allow NTP and HTTPS to `www.ndbc.noaa.gov` for time sync and observations.

To change networks, **hold the center of the top bar for 1.2 seconds and release** or open Wi-Fi setup from Settings. You can also tap the setup prompt on the offline home screen when there are no reports. Press **Cancel** in the lower right to return immediately to the dashboard. The board restores your previous Wi-Fi connection in the background.

The setup form uses HTTP on the password-protected network. The board stores working credentials locally and never prints them to serial. It checks saved BuoyWatch credentials first, then optional `WIFI_SSID` and `WIFI_PASSWORD` definitions in an untracked `arduino_secrets.h` beside the sketch, then the ESP32's saved station settings.

## Explore the display

Swipe left or right on the home screen or tap a bottom tab. Tap the large reading for station details, the small map for the world view, or the waves for an animated ocean scene. The top left opens the menu. **AUTO / HOLD** at the top right toggles category rotation. Auto advances every 30 seconds by default and skips empty categories.

Tabs, menu buttons, zoom and Back respond on finger-down. Swipe across the main content area to change categories. The dashboard slides between categories only during automatic rotation. The board samples the touch panel separately from drawing so that screen updates don't block tap detection.

| View | Touch controls |
| --- | --- |
| World map | Drag to pan. Use − and + to zoom from 1× to 64×. Tap a cluster repeatedly to cycle through nearby buoys. Tap the station at the bottom to open it. **Reset** restores the world view. |
| Top 10 | Swipe sideways to change category. Swipe vertically or use the bottom controls to page through five stations at a time. Tap a row for details. |
| Station | Tap **Save +** or **Remove**. Use **Ocean**, **24 hours**, **Locate** or **Camera** at the bottom. |
| Favorites | Reopen up to ten saved stations by ID, even if they temporarily stop reporting. |
| Buoy cameras | Pick a station. Drag its panorama horizontally or tap the bottom strip to jump to a position. Tap **Refresh** to reload. |
| 24 hours | Swipe sideways or tap a tab to chart waves, wind, water temperature or pressure. Tap **Refresh** for newer readings. |
| Settings | Tap the left or right side of a row to change units, brightness, data refresh or rotation. |

Favorites and settings survive restarts. Choose **Metric** or **Imperial** (ft, mph, °F, inHg) and brightness from 20% to 100% in 20% steps. **Refresh** updates observations and any open chart or camera every 5, 10, 15, 30 or 60 minutes. **Auto rotate** cycles categories every 10, 15, 30, 60 or 120 seconds or stays off.

## How to read the display

The location marker identifies the buoy with the highest significant wave height, strongest sustained wind, lowest pressure, coldest water, warmest water or fastest positive wave rise. Timestamps are UTC observation times. The buoy count includes stations reporting within two hours, even if some measurements are unavailable.

The [station catalog](https://www.ndbc.noaa.gov/activestations.xml) loads at startup and daily. Only stations marked `type="buoy"` qualify. The board fetches [latest observations](https://www.ndbc.noaa.gov/data/latest_obs/latest_obs.txt) every five minutes by default, retries failures after one minute and drops readings at two hours. It keeps a recent wave height when a newer report omits it. Station details give the wave time separately. A dash indicates missing data.

**Ocean scenes** use the buoy's position and UTC to estimate daylight. Wave height, period and wind influence the animation, with fallback motion for missing measurements. The scene is an illustration.

**History** downloads a [station's weather file](https://www.ndbc.noaa.gov/data/realtime2/51001.txt) on demand. The chart covers the last 24 hours in up to 144 ten-minute intervals. Stations report at different rates, so some intervals and measurements may be missing.

**Cameras** use the [NOAA BuoyCAM directory](https://www.ndbc.noaa.gov/kml/buoycams_as_kml.php), refreshed every 30 minutes. The board downloads an actual [panoramic photo](https://www.ndbc.noaa.gov/buoycam.php?station=51001) when you open a camera. Coverage varies, and a station may have no recent picture. NOAA [withholds photos older than 16 hours](https://www.ndbc.noaa.gov/faq/buoycamlinks.shtml).

**Rising** ranks wave height increases per hour. It needs two measurements from the same buoy at least 20 minutes apart and less than two hours old. The board collects them in RAM after each restart.

These are extremes among the available reports. Coverage varies by station and region. Use official marine forecasts for navigation and safety.

## Development

### Simulate touch on the ESP32

Build and upload the separate **buoy-watch-dev** profile to expose the Arduino Maker Workshop v1 test named `touch`. The regular `buoy-watch` profile omits this USB test interface.

1. In Maker Workshop, enable **Allow Firmware Tests** in User settings for the test session.
2. Discover the tests on the uploaded board at 115200 baud. Use the firmware and build IDs it announces.
3. Run **touch** with no parameters and allow 60 seconds for discovery and testing. Disable the setting again after testing if desired.

The test injects GT911 reports into the physical panel's input handler. It exercises the six tabs, swipes, map navigation, station lists, favorites, history, cameras, settings and Wi-Fi gestures. It uses a separate framebuffer and intercepts actions that would write settings, make requests or change Wi-Fi.

Results include checks, failures, GT911 detection and live wave availability. A test fixture fills gaps in current data. Test orientation and sensitivity on the physical panel.

For an online check, leave the board on the dashboard and run **touch** with `{"liveMedia":true}` and a 150-second timeout. This also opens the first NOAA camera, downloads and pans its panorama, then loads that station's history and draws all four charts. The test reports the image width and number of history points. It can fail if NOAA has no current picture or readings. Opening a different page interrupts the online part of the test.

### Run host checks

Run the parser, ranking, map and history tests from the repository root with a C++11 compiler.

```sh
g++ -std=c++11 -Wall -Wextra tests/test_buoy.cpp -o /tmp/buoy-tests
/tmp/buoy-tests
g++ -std=c++11 -Wall -Wextra tests/test_timeline.cpp -o /tmp/buoy-timeline
/tmp/buoy-timeline
```

To check real data and produce sample screens, download the two public files into a temporary directory and pass the matching Unix timestamp.

```sh
g++ -std=c++11 tests/preview.cpp Screen.cpp Ocean.cpp -o /tmp/buoy-preview
cd "$(mktemp -d)"
curl -fsS https://www.ndbc.noaa.gov/activestations.xml -o stations.xml
curl -fsS https://www.ndbc.noaa.gov/data/latest_obs/latest_obs.txt -o latest.txt
now=$(date +%s)
/tmp/buoy-tests stations.xml latest.txt "$now"
/tmp/buoy-preview stations.xml latest.txt "$now"
```

The preview writes 480 × 272 PPM files. To include a chart, use the station ID from the row beginning with `0` in the test output. Replace `44097` below with that ID.

```sh
id=44097
curl -fsS "https://www.ndbc.noaa.gov/data/realtime2/$id.txt" -o history.txt
curl -fsS https://www.ndbc.noaa.gov/kml/buoycams_as_kml.php -o cameras.kml
/tmp/buoy-preview stations.xml latest.txt "$now" history.txt cameras.kml
```

### Regenerate assets

The firmware includes the generated assets. To rebuild them, install Pillow and put `DejaVuSans.ttf`, `DejaVuSans-Bold.ttf` and [Natural Earth 1:110m land](https://raw.githubusercontent.com/nvkelso/natural-earth-vector/master/geojson/ne_110m_land.geojson) saved as `land.geojson` in one directory. Run both commands from the repository root.

```sh
python tools/make_assets.py INPUT_DIRECTORY
python tools/make_map.py INPUT_DIRECTORY/land.geojson
```

`Assets.h` contains the fonts and a 224 × 112 overview. `Land.h` stores the 4096 × 2048 zoomable land layer as scanlines. Natural Earth supplies the public-domain land mask. See the [DejaVu license](FONT-LICENSE.txt) for font terms.

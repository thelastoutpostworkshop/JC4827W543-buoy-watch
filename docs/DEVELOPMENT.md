# BuoyWatch build and development

[User guide](../README.md) · [Install the firmware](#install-the-firmware) · [Network requirements](#network-requirements) · [Touch tests](#simulate-touch-on-the-esp32) · [Host checks](#run-host-checks) · [Regenerate assets](#regenerate-assets)

## Install the firmware

Open [`JC4827W543-buoy-watch.ino`](../JC4827W543-buoy-watch.ino) in Arduino Maker Workshop, select the **buoy-watch** profile and confirm the serial port before uploading. Both profiles in [sketch.yaml](../sketch.yaml) specify COM8 and 115200 baud. Choose the port assigned to your board.

- **Board** — ESP32-S3, 4 MB flash, Huge APP partition, 8 MB OPI PSRAM and USB CDC at boot.
- **Display** — NV3041A on QSPI, CS 45, clock 47, D0–D3 on 21, 48, 40, 39 and backlight on GPIO 1.
- **Capacitive touch** — GT911, SDA 8, SCL 4, INT 3 and reset 38.
- **Dependencies** — Arduino-ESP32 3.3.12, GFX Library for Arduino 1.7.0, TAMC_GT911 1.0.2 and JPEGDEC 1.8.4.

After uploading, follow the [Wi-Fi setup instructions](../README.md#wi-fi-setup) to connect the display.

## Network requirements

Allow NTP for clock synchronization and HTTPS to `www.ndbc.noaa.gov` for data. The setup form uses HTTP on the password-protected temporary network. The board stores working credentials locally and never prints them to serial. It checks saved BuoyWatch credentials first, then optional `WIFI_SSID` and `WIFI_PASSWORD` definitions in an untracked `arduino_secrets.h` beside the sketch, then the ESP32’s saved station settings.

## Simulate touch on the ESP32

Build and upload the separate **buoy-watch-dev** profile to expose the Arduino Maker Workshop v1 test named `touch`. The regular `buoy-watch` profile omits this USB test interface.

1. In Maker Workshop, enable **Allow Firmware Tests** in User settings for the test session.
2. Discover the tests on the uploaded board at 115200 baud. Use the firmware and build IDs it announces.
3. Run **touch** with no parameters and allow 60 seconds for discovery and testing. Disable the setting again after testing if desired.

The test injects GT911 reports into the physical panel's input handler. It exercises the six tabs, swipes, map navigation, station lists, favorites, history, cameras, settings and Wi-Fi gestures. It uses a separate framebuffer and intercepts actions that would write settings, make requests or change Wi-Fi.

Results include checks, failures, GT911 detection and live wave availability. A test fixture fills gaps in current data. Test orientation and sensitivity on the physical panel.

For an online check, leave the board on the dashboard and run **touch** with `{"liveMedia":true}` and a 150-second timeout. This also opens the first NOAA camera, downloads and pans its panorama, then loads that station's history and draws all four charts. The test reports the image width and number of history points. It can fail if NOAA has no current picture or readings. Opening a different page interrupts the online part of the test.

## Run host checks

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

## Regenerate assets

The firmware includes the generated assets. To rebuild them, install Pillow and put `DejaVuSans.ttf`, `DejaVuSans-Bold.ttf` and [Natural Earth 1:110m land](https://raw.githubusercontent.com/nvkelso/natural-earth-vector/master/geojson/ne_110m_land.geojson) saved as `land.geojson` in one directory. Run both commands from the repository root.

```sh
python tools/make_assets.py INPUT_DIRECTORY
python tools/make_map.py INPUT_DIRECTORY/land.geojson
```

`Assets.h` contains the fonts and a 224 × 112 overview. `Land.h` stores the 4096 × 2048 zoomable land layer as scanlines. Natural Earth supplies the public-domain land mask. See the [DejaVu license](../FONT-LICENSE.txt) for font terms.

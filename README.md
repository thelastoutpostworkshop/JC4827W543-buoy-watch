# BuoyWatch

BuoyWatch turns a **JC4827W543C** into a 480 × 272 ocean monitor. It finds extremes across recent NOAA and partner buoy reports, shows each station on a world map, and animates waves using the station's reported height and period when available. It needs Wi-Fi and no API key.

![Example screen rendered from NOAA observations](docs/waves.png)

The screenshot is a sample rendered by the firmware's drawing code. The board downloads its own observations.

## Build and connect

Open `JC4827W543-buoy-watch.ino` in Arduino Maker Workshop, select the `buoy-watch` profile and check your serial port before uploading. The profile uses COM8 and 115200 baud. It targets the ESP32-S3, 4 MB flash with the huge app partition, OPI PSRAM and USB CDC at boot. It pins Arduino-ESP32 3.3.12, GFX Library for Arduino 1.7.0 and TAMC_GT911 1.0.2.

1. On startup the board tries its saved network. Without saved credentials, it displays a temporary Wi-Fi network and a random **eight-digit password**. The code survives a restart during setup. Successful setup, cancellation or a ten-minute timeout retires it.
2. Join **BuoyWatch-XXXX** on a phone or computer using the eight digits on the display. If your phone or computer remembers an older password, forget the BuoyWatch network before reconnecting. Stay connected if warned that this network has no internet. Open **http://192.168.4.1** and enter the name and password for your 2.4 GHz Wi-Fi.
3. Check **Show password** to verify the home network password you just typed. Uncheck it to hide the text. The field is masked again on submission, and the page never retrieves a saved password from the board.
4. The setup network closes after a successful connection or ten minutes. The display synchronizes UTC and fetches the station list followed by the latest observations. The network must allow NTP and HTTPS to www.ndbc.noaa.gov.

To change networks, **hold the top bar for 1.2 seconds and release**. You can also tap the middle of the offline screen when there are no reports. Tap Cancel to exit setup.

The setup form uses HTTP on the password-protected temporary network. The board stores successful credentials in its local Preferences. They are not printed to serial. As an optional alternative, define `WIFI_SSID` and `WIFI_PASSWORD` in an untracked `arduino_secrets.h` next to the sketch. Saved BuoyWatch credentials take precedence, followed by this header and then the ESP32's saved station settings.

## Touch controls

- Tap a bottom tab or swipe horizontally to change categories.
- Tap the map or the large value for the station's readings. Tap again to return.
- Tap the header to switch between automatic rotation and holding a category. Auto advances every 30 seconds and skips categories with no result. Opening details pauses rotation.

## How to read the display

The location marker identifies the buoy with the highest significant wave height, strongest sustained wind, lowest pressure, coldest water, warmest water or fastest positive wave rise. Timestamps are UTC observation times. The buoy count includes stations reporting within two hours, even if some measurements are unavailable.

The [station catalog](https://www.ndbc.noaa.gov/activestations.xml) loads at startup and daily. Only stations marked `type="buoy"` qualify. The [latest observations](https://www.ndbc.noaa.gov/data/latest_obs/latest_obs.txt) refresh every five minutes on the board. NOAA updates and caches files independently, so repeated timestamps are normal. The device retries failed downloads after one minute and drops readings at two hours. It keeps a recent wave height when a newer row omits it. Station details show the separate wave time and use `--` for unavailable values. The animation is illustrative, with a neutral motion when wave data is missing.

**Rising** compares two valid heights for the same buoy, measured at least 20 minutes apart, and ranks the increase in meters per hour. Both readings must be under two hours old. This view needs time to collect observations after a restart. Reports are kept in RAM.

These are extremes among the available reports. Coverage varies by station and region. Use official marine forecasts for navigation and safety.

## Development

### Simulate touch on the ESP32

Build and upload the separate **buoy-watch-dev** profile to expose the Arduino Maker Workshop v1 test named `touch`. The regular `buoy-watch` profile omits this USB test interface.

1. In Maker Workshop, enable **Allow Firmware Tests** in User settings for the test session.
2. Discover the tests on the uploaded board at 115200 baud. Use the firmware and build IDs it announces.
3. Run **touch** with no parameters. Disable the setting again after testing if desired.

The test injects GT911 reports into the same input handler used by the physical panel. It checks all six tab highlights in an offscreen framebuffer, both swipe directions and wraparound, details, automatic rotation controls, Wi-Fi setup gestures, invalid coordinates and multiple contacts. Setup actions are intercepted, so the test cannot disrupt Wi-Fi setup. The display and current selection are preserved.

The result reports the number of checks and failures, whether the GT911 responded at startup, and whether a live wave report was available. When offline, a small fixture exercises the detail view in test memory only. The test cannot confirm the physical panel's orientation or sensitivity.

### Run host checks

Run the portable parser tests from the repository root with a C++11 compiler.

```sh
g++ -std=c++11 -Wall -Wextra tests/test_buoy.cpp -o /tmp/buoy-tests
/tmp/buoy-tests
```

To check real data and produce sample screens, download the two public files into a temporary directory and pass the matching Unix timestamp.

```sh
g++ -std=c++11 tests/preview.cpp Screen.cpp -o /tmp/buoy-preview
cd "$(mktemp -d)"
curl -fsS https://www.ndbc.noaa.gov/activestations.xml -o stations.xml
curl -fsS https://www.ndbc.noaa.gov/data/latest_obs/latest_obs.txt -o latest.txt
/tmp/buoy-tests stations.xml latest.txt "$(date +%s)"
/tmp/buoy-preview stations.xml latest.txt "$(date +%s)"
```

The preview writes PPM files. No asset generation is required for the firmware build. To regenerate `Assets.h`, install Pillow and run `python tools/make_assets.py INPUT_DIRECTORY` with DejaVuSans.ttf, DejaVuSans-Bold.ttf and [Natural Earth 1:110m land](https://raw.githubusercontent.com/nvkelso/natural-earth-vector/master/geojson/ne_110m_land.geojson) saved as land.geojson. Natural Earth supplies the public-domain land mask. See [the font license](FONT-LICENSE.txt) for DejaVu terms.

The capacitive C variant uses an NV3041A display on QSPI (CS 45, clock 47, D0–D3 on 21, 48, 40, 39), backlight GPIO 1 and GT911 touch (SDA 8, SCL 4, INT 3, reset 38).

# BuoyWatch

BuoyWatch turns a **JC4827W543C** touchscreen into a live ocean dashboard. Find the biggest waves among reporting buoys, follow a favorite station, or check how conditions have changed over the last 24 hours. The display reads public observations from NOAA’s National Data Buoy Center over Wi-Fi. No API key is required.

[Wi-Fi setup](#wi-fi-setup) · [Dashboard](#dashboard) · [AUTO and HOLD](#auto-and-hold) · [Find a buoy](#find-a-buoy) · [Station details](#station-details) · [Settings](#settings) · [Build and development](#build-and-development)

![BuoyWatch dashboard showing 6.3 m waves at station 44097 near Block Island](docs/waves.png)

In this example, station **44097** near Block Island reported **6.3 m** waves at **11:30 UTC**. To find out whether the waves are building or easing at today’s leading buoy, tap **Waves**, then the large number, then **24 hours**.

## Wi-Fi setup

If BuoyWatch already knows your network, it connects automatically. For a new board, [install the firmware](#install-the-firmware) first.

1. On your phone or computer, join **BuoyWatch-XXXX** using the eight-digit password shown on the display. Stay connected if your device warns that there’s no internet.
2. Open [http://192.168.4.1](http://192.168.4.1). Enter your 2.4 GHz Wi-Fi name and password. **Show password** reveals what you just typed and hides it again when you submit the form.
3. Choose **Connect**. Once connected, the board saves the working network, closes the temporary network and loads the latest observations.

To switch networks, tap the top-left menu icon, then **Settings → Wi-Fi setup**. You can also hold the **center of the top bar** for 1.2 seconds and release. **Cancel** returns to the dashboard immediately while the board reconnects to your previous network.

The setup code stays valid if the board restarts during setup. It expires when setup ends. An idle setup session closes after ten minutes.

## Dashboard

The large number is the leading reading for the selected category. The station ID and name appear beneath it. The top bar shows the number of reporting buoys and the observation time in **UTC**. The small map marks the station’s location.

| On the dashboard | What happens |
| --- | --- |
| Tap a bottom tab or swipe across the middle | Change category. Swipe left for the next one or right for the previous one. |
| Tap the large reading | Open [station details](#station-details) for the buoy behind the number. |
| Tap the small map | Open the [world map](#world-map) with that buoy selected. |
| Tap the animated water | Open the full-screen [ocean scene](#ocean-scene). |
| Tap the menu icon at the top left | Open **Explore** for the world map, Top 10, Favorites, buoy cameras and settings. |

Tap **Back** to leave a view. From **Explore**, tap **Home** or **Dashboard** to return to the main screen. Tabs, menu buttons, zoom controls and Back respond as soon as you touch them. Start swipes in the middle of the screen.

### AUTO and HOLD

The label at the top right shows the **current mode**. Tap it to switch modes.

- **AUTO** cycles through the six categories in the order below, skipping categories with no qualifying readings. It runs only on the dashboard and pauses while you touch the screen. The default interval is **30 seconds**.
- **HOLD** keeps the current category on screen until you change it. You can still tap a tab or swipe to another category.

**Live readings refresh in both modes.** If you leave **Waves** on HOLD, a different buoy can take the lead on the next update. To follow one particular buoy, save it in [Favorites](#favorites).

### What the six categories measure

| Tab in rotation order | Which buoy leads? | Metric | Imperial |
| --- | --- | --- | --- |
| Waves | Highest significant wave height | m | ft |
| Wind | Strongest sustained wind | m/s | mph |
| Pressure | Lowest atmospheric pressure | hPa | inHg |
| Cold | Coldest water | °C | °F |
| Warm | Warmest water | °C | °F |
| Rising | Fastest increase in wave height per hour | m/h | ft/h |

**Rising** measures how quickly waves are growing. For example, a rise from 2.0 m to 2.5 m in 30 minutes equals **1.0 m/h**. After each restart, BuoyWatch needs two wave readings from the same buoy at least 20 minutes apart. Only positive changes qualify, so this tab can stay empty for a while.

## Find a buoy

### World map

![World map with a ring around the selected buoy and its station name in the bottom bar](docs/map.png)

Open **Explore → World map** to see reporting buoys. Mint dots mark stations, gold dots mark favorites, and a ring identifies the selected buoy.

1. Tap a dot to see its station ID and name in the bottom bar. Tap a cluster repeatedly to cycle through nearby buoys.
2. Drag to pan and use **−** and **+** to zoom from 1× to 64×. Select a buoy at 1× before zooming to center the map on it.
3. Tap **Open** in the bottom bar to see its readings. Tap empty water to clear the selection or **Reset** to return to the world view.

### Top 10

Open **Explore → Top 10** to compare up to ten buoys for the active category. Tap **Category** or swipe sideways to change what you’re comparing. Each page shows five stations. Change pages with **Next** and **Previous** or a vertical swipe. Tap a row to open that station.

### Favorites

Tap **Save +** on a station to add it to **Explore → Favorites**. The list holds up to ten stations and survives restarts. It shows the reading for the category you last selected. To compare wind at your saved buoys, select **Wind** on the dashboard before opening Favorites.

A saved station stays in the list even when it stops reporting. You can still try **24 hours** or **Camera**. To free a slot, open a saved station and tap **Remove**.

## Station details

Tap the large dashboard reading, a station row or **Open** on the map. The station screen shows the buoy’s coordinates, local daylight conditions, wave height, water temperature, wind speed and pressure.

- **Peak period** is the time in seconds between crests of the dominant waves.
- **Wave time** tells you when the buoy measured wave height. It can be earlier than the station report time if the newest report omitted waves.

Tap **Locate** to open the map centered on this station at 8× zoom. **Locate** and **Ocean** require a recent station report. Tap **Save +** to add the station to Favorites.

### Ocean scene

![Illustrated buoy riding waves at dawn near station 44097](docs/scene.png)

Tap **Ocean** to watch the illustrated buoy bob and tilt. Wave height and period shape the motion, and wind speed affects the clouds. The buoy’s position and current time determine whether the scene shows dawn, day, dusk or night. If a reading is missing, the animation uses estimated motion. For a photograph, choose **Camera**.

### 24-hour history

![Wave height chart for station 44097 with the latest reading highlighted on the right](docs/trend.png)

Tap **24 hours** to download the station’s recent history. You can see earlier readings as soon as they load, even if you just powered on the board.

- Tap **Waves**, **Wind**, **Water** or **Pressure**, or swipe sideways to switch charts. **Water** shows water temperature.
- Read from left to right, from 24 hours ago to now. The white dot marks the latest available measurement. Its value and UTC time appear above the chart.
- Tap **Refresh** to request newer observations. If one chart is empty, try another measurement.

### Buoy cameras

Tap **Camera** for the current station or **Explore → Buoy cameras** to browse NOAA’s camera directory. The board downloads the latest available panoramic photo. Drag it sideways to look around, tap the bottom strip to jump across the image, or tap **Refresh** to check for a newer photo.

Some buoys have no camera, and even a listed camera may have no recent picture. NOAA [withholds photos older than 16 hours](https://www.ndbc.noaa.gov/faq/buoycamlinks.shtml).

## Settings

Open **Explore → Settings** and tap the left or right arrow on a row. Changes save automatically. **Refresh** controls how often data is fetched. **Auto rotate** controls how often the dashboard changes category.

| Setting | Choices | Default |
| --- | --- | --- |
| Units | Metric or Imperial | Metric |
| Brightness | 20% to 100% in steps of 20% | 80% |
| Refresh | 5, 10, 15, 30 or 60 minutes, including any open chart or camera | 5 minutes |
| Auto rotate | 10, 15, 30, 60 or 120 seconds, or Off for HOLD | 30 seconds |
| Wi-Fi setup | Open the temporary network to change Wi-Fi | Uses the saved network |

The display remembers your settings, including AUTO or HOLD, across restarts. It starts on **Waves**.

## Missing or delayed readings

- **Offline** — The board retries its saved network. If the network changed, tap the setup prompt on the dashboard or open [Wi-Fi setup](#wi-fi-setup) from Settings. If you can’t join the setup network, forget its old password on your phone and use the code on the display.
- **Retrying** — A download failed. The board tries again after one minute. Previously received readings stay visible until they expire.
- **`--` or an empty category** — The station may report some measurements but omit others. The dashboard count includes every buoy with a report less than two hours old. Each category ranks only buoys with a usable reading.
- **Gaps in a chart** — Reporting intervals vary. The chart can show 144 ten-minute intervals. A break in the line means two measurements are more than 90 minutes apart.

BuoyWatch compares available observations. Coverage varies by region. Use official marine forecasts for navigation and safety.

### Data sources

BuoyWatch loads NOAA’s [station catalog](https://www.ndbc.noaa.gov/activestations.xml) at startup and daily. It selects stations marked `type="buoy"` and checks the [latest observations](https://www.ndbc.noaa.gov/data/latest_obs/latest_obs.txt) at your chosen refresh interval. The [BuoyCAM directory](https://www.ndbc.noaa.gov/kml/buoycams_as_kml.php) updates every 30 minutes. Opening a chart or camera requests the station’s [weather history](https://www.ndbc.noaa.gov/data/realtime2/51001.txt) or [panorama](https://www.ndbc.noaa.gov/buoycam.php?station=51001) on demand.

## Build and development

### Install the firmware

Open `JC4827W543-buoy-watch.ino` in Arduino Maker Workshop, select the **buoy-watch** profile and confirm the serial port before uploading. Both profiles in [sketch.yaml](sketch.yaml) specify COM8 and 115200 baud. Choose the port assigned to your board.

- **Board** — ESP32-S3, 4 MB flash, Huge APP partition, 8 MB OPI PSRAM and USB CDC at boot.
- **Display** — NV3041A on QSPI, CS 45, clock 47, D0–D3 on 21, 48, 40, 39 and backlight on GPIO 1.
- **Capacitive touch** — GT911, SDA 8, SCL 4, INT 3 and reset 38.
- **Dependencies** — Arduino-ESP32 3.3.12, GFX Library for Arduino 1.7.0, TAMC_GT911 1.0.2 and JPEGDEC 1.8.4.

### Network requirements

Allow NTP for clock synchronization and HTTPS to `www.ndbc.noaa.gov` for data. The setup form uses HTTP on the password-protected temporary network. The board stores working credentials locally and never prints them to serial. It checks saved BuoyWatch credentials first, then optional `WIFI_SSID` and `WIFI_PASSWORD` definitions in an untracked `arduino_secrets.h` beside the sketch, then the ESP32’s saved station settings.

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

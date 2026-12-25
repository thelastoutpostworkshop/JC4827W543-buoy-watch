# BuoyWatch

BuoyWatch turns a **JC4827W543C** touchscreen into a live ocean dashboard. Find the biggest waves among reporting buoys, follow a favorite station, or check how conditions have changed over the last 24 hours. The display reads public observations from NOAA’s National Data Buoy Center over Wi-Fi. No API key is required.

[Wi-Fi setup](#wi-fi-setup) · [Dashboard](#dashboard) · [AUTO and HOLD](#auto-and-hold) · [Find a buoy](#find-a-buoy) · [Station details](#station-details) · [Settings](#settings) · [Build and development](docs/DEVELOPMENT.md)

![BuoyWatch dashboard with the Settings gear at the top right and 5.8 m waves at station 44097](docs/waves.png)

In this example, station **44097** near Block Island reported **5.8 m** waves at **07:30 EST** (12:30 UTC). Switch to Imperial in [Settings](#settings) and the same reading appears as **19.0 ft**. To see whether waves are building or easing, tap **Waves**, then the large number, then **24 hours**.

## Wi-Fi setup

If BuoyWatch already knows your network, it connects automatically. For a new board, [install the firmware](docs/DEVELOPMENT.md#install-the-firmware) first.

1. On your phone or computer, join **BuoyWatch-XXXX** using the eight-digit password shown on the display. Stay connected if your device warns that there’s no internet.
2. Open [http://192.168.4.1](http://192.168.4.1). Enter your 2.4 GHz Wi-Fi name and password. **Show password** reveals what you just typed and hides it again when you submit the form.
3. Choose **Connect**. Once connected, the board saves the working network, closes the temporary network and loads the latest observations.

To switch networks, tap the **gear** at the far right of the dashboard, then **General → Wi-Fi setup**. You can also hold the **center of the top bar** for 1.2 seconds and release. **Cancel** returns to the dashboard immediately while the board reconnects to your previous network.

The setup code stays valid if the board restarts during setup. It expires when setup ends. An idle setup session closes after ten minutes.

## Dashboard

The large number is the leading reading for the selected category. The station ID and name appear beneath it. The top bar shows the number of reporting buoys and the observation time in your [selected time zone](#time). The small map marks the station’s location.

| On the dashboard | What happens |
| --- | --- |
| Tap a bottom tab or swipe across the middle | Change category. Swipe left for the next one or right for the previous one. |
| Tap the large reading | Open [station details](#station-details) for the buoy behind the number. |
| Tap the small map | Open the [world map](#world-map) with that buoy selected. |
| Tap the water | Open the full-screen [ocean scene](#ocean-scene). |
| Tap the menu icon at the top left | Open **Explore** for the world map, Top 10, Favorites, buoy cameras and settings. |
| Tap the gear at the far right | Open [Settings](#settings) directly. |

Tap **Back** to leave a view. From **Explore**, tap **Home** or **Dashboard** to return to the main screen. Tabs, menu buttons, zoom controls and Back respond as soon as you touch them. Start swipes in the middle of the screen.

### AUTO and HOLD

The label just left of the gear shows the **current mode**. Tap it to switch modes.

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

The table shows the standard wind units. In [Settings](#settings), you can choose **km/h** or **kn** (knots) for wind independently of the other measurements.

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
- Read from left to right, from 24 hours ago to now. The white dot marks the latest available measurement. Its value and observation time appear above the chart.
- Tap **Refresh** to request newer observations. If one chart is empty, try another measurement.

### Buoy cameras

Tap **Camera** for the current station or **Explore → Buoy cameras** to browse NOAA’s camera directory. The board downloads the latest available panoramic photo. Drag it sideways to look around, tap the bottom strip to jump across the image, or tap **Refresh** to check for a newer photo.

Some buoys have no camera, and even a listed camera may have no recent picture. NOAA [withholds photos older than 16 hours](https://www.ndbc.noaa.gov/faq/buoycamlinks.shtml).

## Settings

Tap the **gear** at the far right of the dashboard or open **Explore → Settings**. Choose **General**, **Display** or **Time** at the bottom. Changes save automatically. Your favorites and existing settings carry over when you upgrade.

| General | Display |
| --- | --- |
| ![Units, wind speed, refresh interval and Wi-Fi setup](docs/settings.png) | ![Brightness, automatic rotation, startup category and motion](docs/display.png) |

### General

- **Units** — Tap **Metric** (default) or **Imperial**.
- **Wind speed** — The first choice follows Units, showing **m/s** for Metric or **mph** for Imperial. If you choose **km/h** or **kn** (knots), wind keeps that unit even when you switch between Metric and Imperial.
- **Refresh** — Use the arrows to update observations and any open chart or camera every 5, 10, 15, 30 or 60 minutes. The default is 5 minutes.
- **Wi-Fi setup** — Open the [setup network](#wi-fi-setup) to change Wi-Fi.

### Display

- **Brightness** — Use the arrows to adjust brightness from 20% to 100% in steps of 20%. The default is 80%.
- **Auto rotate** — Use the arrows to change category every 10, 15, 30, 60 or 120 seconds, or choose **Off** for [HOLD](#auto-and-hold). The default is 30 seconds.
- **Start on** — Choose any of the six categories for the next startup. The default is **Waves**.
- **Motion** — **Full** (default) animates the ocean and slides between categories during automatic rotation. **Reduced** keeps the ocean still and switches categories instantly. **AUTO** continues to rotate until you choose **HOLD**.

### Time

![Time settings showing Eastern time and UTC in 12-hour format](docs/time.png)

Choose **Local** or **UTC** under **Show time**. Use the arrows beside **Local zone** to choose your time zone. The two clocks show the current date and time side by side. The dashboard, station details, wave time and charts show when the buoy took each reading.

Under **Format**, tap **12-hour** for times like **1:05 PM** or **24-hour** for **13:05**. The format applies to both Local and UTC and saves automatically. The default is **24-hour**.

**Local** defaults to **Eastern** (Toronto). The display uses **EST** in winter and **EDT** during daylight saving time. Each timestamp uses the offset in effect when the reading was taken. Switching to UTC keeps your local zone saved.

The available presets are Eastern, Central, Mountain, Pacific, Alaska, Hawaii, Arizona, Saskatchewan, Newfoundland and Atlantic. Hawaii, Arizona and Saskatchewan use fixed offsets. The other presets follow the North American daylight saving schedule. The ocean scene always follows daylight at the buoy’s location.

## Missing or delayed readings

- **Offline** — The board retries its saved network. If the network changed, tap the setup prompt on the dashboard or open [Wi-Fi setup](#wi-fi-setup) from Settings. If you can’t join the setup network, forget its old password on your phone and use the code on the display.
- **Retrying** — A download failed. The board tries again after one minute. Previously received readings stay visible until they expire.
- **`--` or an empty category** — The station may report some measurements but omit others. The dashboard count includes every buoy with a report less than two hours old. Each category ranks only buoys with a usable reading.
- **Gaps in a chart** — Reporting intervals vary. The chart can show 144 ten-minute intervals. A break in the line means two measurements are more than 90 minutes apart.

BuoyWatch compares available observations. Coverage varies by region. Use official marine forecasts for navigation and safety.

### Data sources

BuoyWatch loads NOAA’s [station catalog](https://www.ndbc.noaa.gov/activestations.xml) at startup and daily. It selects stations marked `type="buoy"` and checks the [latest observations](https://www.ndbc.noaa.gov/data/latest_obs/latest_obs.txt) at your chosen refresh interval. The [BuoyCAM directory](https://www.ndbc.noaa.gov/kml/buoycams_as_kml.php) updates every 30 minutes. Opening a chart or camera requests the station’s [weather history](https://www.ndbc.noaa.gov/data/realtime2/51001.txt) or [panorama](https://www.ndbc.noaa.gov/buoycam.php?station=51001) on demand.

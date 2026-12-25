# BuoyWatch

BuoyWatch turns a **JC4827W543C** touchscreen into a live ocean dashboard. Find the biggest waves among reporting buoys, follow a favorite station, or check how conditions have changed over the last 24 hours. The display reads public observations from NOAA’s National Data Buoy Center and tropical advisories from the National Hurricane Center over Wi-Fi. No API key is required.

[Startup and sound](#startup-and-sound) · [About](#about-buoywatch) · [Wi-Fi setup](#wi-fi-setup) · [Dashboard](#dashboard) · [AUTO and HOLD](#auto-and-hold) · [Find a buoy](#find-a-buoy) · [Station details](#station-details) · [Storms and alerts](#storms-and-alerts) · [Settings](#settings) · [Build and development](docs/DEVELOPMENT.md)

![BuoyWatch dashboard with the Settings gear at the top right and 6.4 m waves at station 44150](docs/waves.png)

In this example, station **44150** at La Have Bank reported **6.4 m** waves at **08:00 EST** (13:00 UTC). Switch to Imperial in [Settings](#settings) and the same reading appears as **21.0 ft**. To see whether waves are building or easing, tap **Waves**, then the large number, then **24 hours**.

## Startup and sound

![The BuoyWatch sunrise intro with a flashing buoy and expanding rings](docs/intro.png)

[Watch the intro with sound](docs/intro.mp4)

A short chime accompanies the sunrise while BuoyWatch connects to Wi-Fi. Tap anywhere to skip both the animation and sound. The same tap won’t hit a control on the next screen.

Open the **gear → Sound** to change these settings.

![Sound settings with volume at 30 percent, Play intro selected and preview controls](docs/sound.png)

- **Volume** starts at **30%**. Use **−** or **+** for 10% steps, or tap a bar to jump to a level. Turn it down to **0%** to mute the speaker and keep the animation.
- **On startup** lets you play the intro or skip it entirely. The board remembers both settings after a restart.
- **Test sound** plays the chime at the selected level. Tap **Stop sound** to end it early.
- **Replay intro** plays the sequence on demand, even when startup is set to Skip. It returns to the same page. With **Display → Motion → Reduced**, the intro shows a still image.

## About BuoyWatch

![The Last Outpost Workshop creator and the QR code for Maker Tools](docs/about.png)

Open **Explore → About** or **Settings → Sound → About BuoyWatch** to read [how The Last Outpost Workshop began](https://thelastoutpostworkshop.github.io/about/). Scan the QR code to open [Maker Tools](https://thelastoutpostworkshop.github.io/makertools/) on your phone. The picture and QR code are stored on the display and work offline. **Replay** plays the intro again.

## Wi-Fi setup

If BuoyWatch already knows your network, it connects automatically. For a new board, [install the firmware](docs/DEVELOPMENT.md#install-the-firmware) first.

1. On your phone or computer, join **BuoyWatch-XXXX** using the eight-digit password shown on the display. Stay connected if your device warns that there’s no internet.
2. Open [http://192.168.4.1](http://192.168.4.1). Enter your 2.4 GHz Wi-Fi name and password. **Show password** reveals what you just typed and hides it again when you submit the form.
3. Choose **Connect**. Once connected, the board saves the working network, closes the temporary network and loads the latest observations.

To switch networks, tap the **gear** at the far right of the dashboard, then **General → Wi-Fi setup**. You can also hold the **center of the top bar** for 1.2 seconds and release. **Cancel** returns to the dashboard immediately while the board reconnects to your previous network.

The setup code stays valid if the board restarts during setup. It expires when setup ends. An idle setup session closes after ten minutes.

## Dashboard

By default, the large number is the leading reading for the selected category. The station ID and name appear beneath it. The top bar shows the number of reporting buoys and the observation time in your [selected time zone](#time). The small map marks the station’s location.

| On the dashboard | What happens |
| --- | --- |
| Tap a bottom tab or swipe across the middle | Change category. Swipe left for the next one or right for the previous one. |
| Tap the large reading | Open [station details](#station-details) for the buoy behind the number. |
| Tap the small map | Open the [world map](#world-map) with that buoy selected. |
| Tap the water | Open the full-screen [ocean scene](#ocean-scene). |
| Tap the menu icon at the top left | Open **Explore** for the world map, Top 10, Favorites, buoy cameras and settings. |
| Tap the gear at the far right | Open [Settings](#settings) directly. |

Tap **Back** to leave a view. From **Explore**, tap **More tools** to find a buoy, check for storms or view your records. **Home** returns from either menu to the dashboard. In Explore, tap **About** at the top right for the Workshop story and QR code.

| Explore | More tools |
| --- | --- |
| ![Explore with map, rankings, favorites, cameras and settings](docs/explore.png) | ![Tools for search, nearby stations, storms and alerts](docs/tools.png) |

Tabs, menu buttons, zoom controls and Back respond as soon as you touch them. Start swipes in the middle of the screen.

### AUTO and HOLD

The label just left of the gear shows the **current mode**. Tap it to switch modes.

- **AUTO** normally cycles through the six categories in the order below, skipping categories with no qualifying readings. It runs only on the dashboard and pauses while you touch the screen. The default interval is **30 seconds**.
- **HOLD** keeps the current category on screen until you change it. You can still tap a tab or swipe to another category.

**Live readings refresh in both modes.** If you leave **Waves** on HOLD, a different buoy can take the lead on the next update. To stay with one buoy, open its station page and tap **Pin**. To cycle through saved buoys, open **Explore → Favorites → Rotate**.

| What you want to see | What to choose |
| --- | --- |
| The largest waves across the region | **Waves** and **HOLD** in Leaders mode |
| All available categories from one buoy | **Pin** on its station page, then **AUTO** |
| Wind at each saved buoy | **Wind**, then **Explore → Favorites → Rotate** |
| Just one reading from one buoy | **Pin** the station, choose a tab and select **HOLD** |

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

### Search and Nearby

| Search | Nearby |
| --- | --- |
| ![Search reporting buoys with the on-screen keyboard](docs/search.png) | ![Nearby stations in order of distance from a sample location](docs/nearby.png) |

- **Explore → More tools → Search** finds part of a station’s name or ID. Use **Next** or **Prev** for more results. Tap a result to open the station. Search uses the available reports, so a silent station may be missing.
- **Explore → More tools → Nearby → Set home** lets you enter latitude and longitude in decimal degrees. Enter positive numbers and tap the hemisphere buttons to choose N or S and E or W. For example, Toronto is roughly **43.65 N**, **79.38 W**. Tap **Save home** to list the 12 closest reporting stations in kilometres or miles. Your coordinates stay on the display. Use **Edit home → Clear → Confirm** to erase them.

### Regions

In **Settings → More → Watch**, use the arrows beside **Region**. Choose Worldwide, Great Lakes, Hawaii, Caribbean, Pacific, Atlantic, Gulf or Alaska. These are approximate geographic windows, so some overlap. The region filters leaders, Top 10, map dots, Storm Watch and alert limits. Favorites, pins, search, nearby stations, camera listings, tropical systems and personal records keep their own scope.

### World map

![World map with a ring around the selected buoy and its station name in the bottom bar](docs/map.png)

Open **Explore → World map** to see reporting buoys. In the default theme mint dots mark stations, gold dots mark favorites, and a ring identifies the selected buoy.

1. Tap a dot to see its station ID and name in the bottom bar. Tap a cluster repeatedly to cycle through nearby buoys.
2. Drag to pan and use **−** and **+** to zoom from 1× to 64×. Select a buoy at 1× before zooming to center the map on it.
3. Tap **Open** in the bottom bar to see its readings. Tap empty water to clear the selection or **Reset** to return to the world view.

Tap the **map title** to cycle through **Buoys**, **Waves**, **Wind** and **Water** temperature. Blue means low, yellow means midrange, red means high and grey means unavailable. The bottom bar shows the limits for each layer until you tap a buoy to see its value. High readings pulse when motion is set to Full.

### Top 10

Open **Explore → Top 10** to compare up to ten buoys for the active category. Tap **Category** or swipe sideways to change what you’re comparing. Each page shows five stations. Change pages with **Next** and **Previous** or a vertical swipe. Tap a row to open that station.

### Favorites

Tap **Save +** on a station to add it to **Explore → Favorites**. The list holds up to ten stations and survives restarts. It shows the reading for the category you last selected. To compare wind at your saved buoys, select **Wind** on the dashboard before opening Favorites.

A saved station stays in the list even when it stops reporting. You can still try **24 hours** or **Camera**. To free a slot, open a saved station and tap **Remove**.

Tap **Rotate** on the Favorites list to return to the dashboard and automatically cycle through your available favorites. The category stays fixed and the interval follows **Display → Auto rotate**. **HOLD** pauses the cycle. Tap **Leaders** in Favorites to restore category rotation.

A pin takes priority over rotation and survives restarts. Tap **Unpin** on the station page or under **Settings → More → Watch** to return to the previous cycle. If the pinned buoy stops reporting, the display tells you. In either station mode, **Cold** and **Warm** both show that station’s water temperature. A missing value appears as **--**.

## Station details

![Station details with buttons to pin, compare and open the compass](docs/detail.png)


Tap the large dashboard reading, a station row or **Open** on the map. The station screen shows the buoy’s coordinates, local daylight conditions, wave height, water temperature, wind speed and pressure.

- **Peak period** is the time in seconds between crests of the dominant waves.
- **Wave time** tells you when the buoy measured wave height. It can be earlier than the station report time if the newest report omitted waves.

Tap **Locate** to open the map centered on this station at 8× zoom. **Locate** and **Ocean** require a recent station report. Tap **Save +** to add the station to Favorites.

**Trend arrows** show whether wave height, wind, pressure or water temperature went up or down since a comparable observation. A horizontal mark means steady. With no comparable reading from 20 to 119 minutes earlier, the mark stays blank. Allow time for the board to collect samples after a restart.

| Compare | Compass |
| --- | --- |
| ![Two stations side by side with observation times](docs/compare.png) | ![Wind compass with direction, speed and peak gust](docs/compass.png) |

- **Compare** opens a search for the second buoy. Compare both readings and report times, then tap **Change** to pick a different station.
- **Compass** points toward the direction the wind comes from, in degrees from true north. The moving streaks travel downwind. Speed and peak gust use your wind units. Some stations omit direction or gusts.

### Ocean scene

![Illustrated buoy riding waves at La Have Bank](docs/scene.png)

Tap **Ocean** to watch the illustrated buoy bob and tilt. Wave height, period and wind shape the motion, whitecaps and spray. Pressure and wind influence the illustrated clouds. The buoy’s position and current time determine whether the scene shows dawn, day, dusk or night. At night the scene shows the approximate lunar phase for the date. It does not predict when the moon will be visible. If a reading is missing, the animation uses estimated motion. For a photograph, choose **Camera**.

### 24-hour history

![Wave height chart for station 44150 with the latest reading highlighted on the right](docs/trend.png)

Tap **24 hours** to download the station’s recent history. You can see earlier readings as soon as they load, even if you just powered on the board.

- Tap **Waves**, **Wind**, **Water** or **Pressure**, or swipe sideways to switch charts. **Water** shows water temperature.
- Read from left to right, from 24 hours ago to now. The white dot marks the latest available measurement. Its value and observation time appear above the chart.
- Tap **Refresh** to request newer observations. If one chart is empty, try another measurement.

### Buoy cameras

Tap **Camera** for the current station or **Explore → Buoy cameras** to browse NOAA’s camera directory. The board downloads the latest available panoramic photo. Drag it sideways to look around, tap the bottom strip to jump across the image, or tap **Refresh** to check for a newer photo.

Tap **Play** in the camera directory to start a slideshow from the first station on the current page. Each available panorama stays up for about 20 seconds and pans automatically in Full motion. Failed images are skipped after a short delay. **Stop** leaves the current image open and **Back** returns to the list.

Some buoys have no camera, and even a listed camera may have no recent picture. NOAA [withholds photos older than 16 hours](https://www.ndbc.noaa.gov/faq/buoycamlinks.shtml).

## Storms and alerts

Open **Explore → More tools** for these four views.

### Storm Watch

Storm Watch looks for fast changes in the selected region and lists up to ten buoys, with those showing more signals first. Each row shows the qualifying changes scaled to one hour. Tap it to inspect the station.

| Signal | Change per hour |
| --- | --- |
| Falling pressure | Down at least 2 hPa |
| Building waves | Up at least 0.5 m |
| Increasing wind | Up at least 3 m/s |

The board compares readings from the same buoy 20 to 119 minutes apart. A single signal is enough to appear. These are observed changes and can occur without a storm.

### Hurricanes

**Hurricanes** shows the active tropical systems in the National Hurricane Center feed, including tropical depressions and tropical storms. Tap a system for its reported center, wind, category when available, update time and the three closest reporting buoys. Tap a buoy to see its measurements. The list shows the age of the last check and indicates when the feed is retrying.

This view covers NHC reports for the Atlantic and eastern and central North Pacific. It shows the latest reported position. For forecasts and warnings, consult the [National Hurricane Center](https://www.nhc.noaa.gov/).

### Alert limits and history

| Limits | History |
| --- | --- |
| ![Example alert thresholds](docs/alerts.png) | ![Threshold crossings with station IDs and report times](docs/events.png) |

1. Choose a **Region** in **Settings → More → Watch**. Use Worldwide to watch all reporting buoys.
2. Open **Alerts**. The arrows cycle through limits for high waves, strong wind, low pressure and warm water. Each starts **Off**. Display units follow Settings, and changing units preserves the physical threshold.
3. Tap **Back** or **History** to check the latest reports. When a regional extreme meets a limit, **Alert !** appears on the dashboard. Tap it to see the active limits marked with dots.
4. Open **History** for the last 16 crossings. Tap a row to open that station. The time is the observation time. One continuous event generates one entry per limit, even if the leading buoy changes. A return inside the limit allows another crossing. A change to a limit or region starts a fresh check.

Alerts appear on the display only. Missing readings can delay a change. Cached reports never trigger new events. Use official marine forecasts and warnings for safety decisions.

### Personal records

**Records** remembers the highest waves, strongest sustained wind and lowest pressure observed worldwide while your display has been receiving data. Each record includes its station and observation time. Records and alert history survive a restart.

## Settings

Tap the **gear** at the far right of the dashboard or open **Explore → Settings**. Choose **General**, **Display**, **Time** or [**Sound**](#startup-and-sound) at the bottom. Tap **More** in the upper right for Watch, Screen and System. Changes save automatically. Your favorites and existing settings carry over when you upgrade.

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
- **Motion** — **Full** (default) animates the ocean and slides between categories during automatic rotation. **Reduced** keeps the ocean still and switches categories instantly. Reduced motion also stops map pulses, wind streaks and automatic panning of camera images. **AUTO** continues to rotate until you choose **HOLD**.

### Time

![Time settings showing Eastern time and UTC in 12-hour format](docs/time.png)

Choose **Local** or **UTC** under **Show time**. Use the arrows beside **Local zone** to choose your time zone. The two clocks show the current date and time side by side. The dashboard, station details, wave time and charts show when the buoy took each reading.

Under **Format**, tap **12-hour** for times like **1:05 PM** or **24-hour** for **13:05**. The format applies to both Local and UTC and saves automatically. The default is **24-hour**.

**Local** defaults to **Eastern** (Toronto). The display uses **EST** in winter and **EDT** during daylight saving time. Each timestamp uses the offset in effect when the reading was taken. Switching to UTC keeps your local zone saved.

The available presets are Eastern, Central, Mountain, Pacific, Alaska, Hawaii, Arizona, Saskatchewan, Newfoundland and Atlantic. Hawaii, Arizona and Saskatchewan use fixed offsets. The other presets follow the North American daylight saving schedule. The ocean scene always follows daylight at the buoy’s location.

### More settings

| Watch | Screen |
| --- | --- |
| ![Region and cycle preferences](docs/watch.png) | ![Theme, local dimming hours and sleep timeout](docs/night.png) |

**Watch** changes the [region](#regions), switches between Leaders and Favorites, lets you unpin a station and opens [alert limits](#alert-limits-and-history).

**Screen** controls how the display looks and when it lights up.

- **Theme** cycles through Ocean Blue, Midnight, Amber and High Contrast.
- **Dim from** and **Until** set a daily dimming period. Choose **22:00** and **07:00** to dim overnight. The schedule uses the saved local zone even when the display shows UTC. Choose **Off** for the start or set matching hours to disable dimming. Dimming waits for clock sync.
- **Sleep after** turns the backlight off after 30 seconds or 1, 5, 10 or 30 minutes without touch. A single tap wakes the display and consumes that tap. Data updates continue in the background. Sleep and dimming are off by default.

**System** has four tools.

| Tool | What to check |
| --- | --- |
| Device information | Firmware build, uptime, free memory, touch controller, panel errors and last download |
| Network status | Wi-Fi signal, clock sync, NOAA observations, camera directory and NHC updates |
| Touch accuracy | Tap the bright circles. The dot indicates where your tap registered. The readout shows the distance from the target center in pixels. |
| LCD colors | Tap the bars to cycle through red, green, blue, white and black. Use **Back** to exit. |

## Missing or delayed readings

**Cache** on the dashboard indicates a saved snapshot. The label gives the time since download when the clock is synced, or the saved date until then. The last available snapshot stays in memory during outages. The board also saves up to 17 reports to flash, prioritizing the pin, favorites and category leaders. To limit flash wear it writes at most once every three hours. After a restart, some stations may be missing or older than the last reading you saw. Live reports replace the snapshot once service returns.

- **Offline** — The board retries its saved network. If the network changed, tap the setup prompt on the dashboard or open [Wi-Fi setup](#wi-fi-setup) from Settings. If you can’t join the setup network, forget its old password on your phone and use the code on the display.
- **Retrying** — A download failed. The board tries again after one minute. Previously received readings stay visible until they expire.
- **`--` or an empty category** — The station may report some measurements but omit others. The dashboard count includes every buoy with a report less than two hours old. Each category ranks only buoys with a usable reading.
- **Gaps in a chart** — Reporting intervals vary. The chart can show 144 ten-minute intervals. A break in the line means two measurements are more than 90 minutes apart.

BuoyWatch compares available observations. Coverage varies by region. Use official marine forecasts for navigation and safety.

### Data sources

BuoyWatch loads NOAA’s [station catalog](https://www.ndbc.noaa.gov/activestations.xml) at startup and daily. It selects stations marked `type="buoy"` and checks the [latest observations](https://www.ndbc.noaa.gov/data/latest_obs/latest_obs.txt) at your chosen refresh interval. The [NHC tropical systems feed](https://www.nhc.noaa.gov/CurrentStorms.json) updates on the display every 15 minutes, with a five-minute retry on failure. The [BuoyCAM directory](https://www.ndbc.noaa.gov/kml/buoycams_as_kml.php) updates every 30 minutes. Opening a chart or camera requests the station’s [weather history](https://www.ndbc.noaa.gov/data/realtime2/51001.txt) or [panorama](https://www.ndbc.noaa.gov/buoycam.php?station=51001) on demand.

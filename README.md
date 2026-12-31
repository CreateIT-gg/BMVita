<div align="center">

<img src="assets/icon0.png" width="96" alt="BMVita app icon">

# BMVita

**A BMW and MINI instrument dashboard for the PS Vita**

[Download](https://github.com/CreateIT-gg/BMVita/releases) · [Watch the demo](docs/media/demo.mp4) · [Install](#install-and-try-it) · [Controls](#dashboard-controls) · [Connect to the car](#connect-to-enet_wifi) · [Build](#build-from-source)

<img src="docs/media/drive.webp" width="860" alt="Drive view running in the simulator. The boost needle sweeps while four side gauges update, and the screen edges glow as RPM climbs.">

<sub>Recorded from the app's own renderer at the Vita's 960×544 resolution, with simulated readings.</sub>

</div>

Put boost or a tachometer in the center, choose four side gauges and check the last 30 seconds of any sensor with one tap. BMVita runs entirely on the Vita, without a phone, Android Auto, system plugin or server.

- **17 gauges** with peaks, history and US or metric units
- **Shift light** around the edge of the screen, with a threshold for each car
- **510 BMW and MINI F-series variants**, each model with its own saved dashboard
- **Simulator** built in, so you can try everything without a car
- **Read-only ENET connection** over Wi-Fi (experimental)

**New in 0.3.2** — **Data source** in Garage shows the source in use and switches between ENET and Simulator with one press. Garage shows the name of the Wi-Fi network the Vita is on. **Triangle** in Garage now shows a reminder to select your adapter before it opens Vita Settings. Press **Cross** to continue or **Circle** to stay in BMVita.

**New in 0.3.1** — Every F-series chassis has its own Garage illustration, drawn to its real proportions. The shift light starts with a slow yellow pulse, quickens through orange to red and pulses fast at the threshold. Restoring the factory redline is now a row on the Shift light page. The OLED design from 0.2.1 keeps the background true black with a continuous illuminated dial, large fixed-width numbers and smooth needle and chart motion. The numeric readouts show the latest valid samples directly.

**Status** — Every screenshot and clip on this page uses simulated data and the same 960×544 renderer as the VPK. Version 0.3.2 still needs physical Vita and vehicle testing. Live ENET support is experimental. Choosing a car in Garage does not guarantee its engine controller will supply any particular reading.

## See it running

| Drive, Grid and Trace | Shift light |
| --- | --- |
| ![Switching from Drive to Grid, moving the highlight, then opening the boost trace](docs/media/views.webp) | ![Revving past the 6,500 rpm threshold as the screen edges pulse from yellow through orange to red](docs/media/shift.webp) |
| **Square** cycles the three views. | A slow yellow pulse quickens to red, then pulses fast at the threshold. |

| Arrange your gauges | Pick your car |
| --- | --- |
| ![Replacing the oil temperature gauge with a tachometer](docs/media/arrange.webp) | ![Browsing MINI chassis and models in Garage](docs/media/garage.webp) |
| **Cross** opens Arrange. Choose a slot, then a gauge. | **Start → Square** opens the vehicle selector. |

[Watch the full demo](docs/media/demo.mp4) (61 seconds, 2.9 MB, no sound).

### Themes

Press **Triangle** on the dashboard to change color. The background stays true black, so those pixels are off on the OLED screen.

| Sunset | Glacier | Matcha |
| --- | --- | --- |
| ![Sunset theme, orange and teal](docs/themes/sunset.png) | ![Glacier theme, blue and violet](docs/themes/glacier.png) | ![Matcha theme, green](docs/themes/matcha.png) |

| Arcade | Rally |
| --- | --- |
| ![Arcade theme, pink and blue](docs/themes/arcade.png) | ![Rally theme, yellow and white](docs/themes/rally.png) |

## Install and try it

1. On a homebrew-enabled Vita, use VitaShell USB mode to copy `BMVita-0.3.2.vpk` to `ux0:VPK/` or another folder. Exit USB mode, open the VPK and install it. Version 0.3.2 uses title ID `BMVITA001` and Vita package version `00.32`. To update, install the new VPK over the old app. Your settings stay in `ux0:data/BMVita`.

   **Two BMVita icons after an update?** Versions up to 0.3.0 did not all carry the same content ID, which is the likely cause. Delete every BMVita icon from the home screen once, then install the latest VPK. Settings are kept. From 0.3.1 on, every version uses the same ID.
2. Open BMVita. It starts in **Auto ENET_WIFI** by default. To try the dashboard without a car, press **Start** for Garage and set **Data source** to **Simulator** with **Left / Right**, **Cross** or a tap. Look for **SIMULATOR** in the top right.
3. Push the left stick up for more simulated throttle or down for less. Let go to resume the automatic sweep. Tap a side gauge to swap it into the center.
4. To stay offline next time, set **Garage → On launch → Simulator**. **Data source** changes the current session. **On launch** changes the next one.

## Choose your car

Press **Start → Square** or tap the car in Garage. Choose the make, chassis, model and year. For a 2019 Cooper S Clubman, pick **MINI → F54 → Cooper S → 2019**. Choose **Cooper S ALL4** for the all-wheel-drive model.

| Garage | Vehicle selector |
| --- | --- |
| ![Garage with dashboard settings and vehicle illustration](docs/garage.png) | ![Vehicle selector with chassis, model and year choices](docs/vehicle.png) |

- Use **Up / Down** to choose a field and **Left / Right** to change its value. **L / R** cycle chassis.
- Press **Cross** to open the list. Use the D-pad to browse, **L / R** to jump five entries and **Cross** to accept a choice.
- Press **Start** on the selector or tap **Load dashboard** to save. **Circle** backs out of a list or cancels the selection.

Garage has 510 choices across the F-series catalogues. See [57 MINI variants across eight chassis](docs/mini-catalogue.md) and [453 BMW variants across 51 chassis](docs/bmw-catalogue.md) for year ranges, regional differences and RPM sources. Every chassis has its own illustration, 94 in all, with separate drawings for versions such as M cars, John Cooper Works and Cooper SE. Check the chassis and badge on your car when years overlap.

**Each model and chassis remembers** five gauge positions, dashboard view, theme, units, side gauge style, RPM override and shift light mode. Years of the same model share a dashboard. Changing models resets readings, peaks and chart history. Returning to a model recalls its layout.

**All models share** the launch preference, ENET discovery mode and gateway address. The Vita remembers the last selected car and year in `ux0:data/BMVita/settings.ini` and keeps the previous valid file as `settings.ini.bak`.

**Upgrading from 0.1 or 0.2?** Your old dashboard becomes the 2019 F54 Cooper S profile on the next save. Version 0.1 settings gain automatic startup and 0.2 settings keep your launch choice.

## Set the shift light

In Garage press **R**, or tap **Shift light** in Grid. Select **Off**, **Glow** or **Pulse**. Use the simulator and hold the left stick up to preview the cue.

| Shift light settings | Tachometer |
| --- | --- |
| ![RPM threshold and shift light modes](docs/shift.png) | ![Tachometer and shift light in the simulator](docs/tach.png) |

- **Glow** begins above 80% of the selected RPM. The edges brighten steadily from yellow through orange to red. **Pulse** uses the same colors with a slow pulse that quickens as RPM climbs, then a fast red pulse at the threshold. **Off** disables the edge effect.
- Use **Up / Down** to choose a row. On **Redline**, **Left / Right** adjust by 50 rpm and **L / R** by 500 rpm. The override range is 2,000–12,000 rpm. Choose **Restore factory redline** to drop your override. On models without a published value the row reads **Clear custom redline**. Press **Start** or tap **Save for this model** to apply. **Circle** cancels.
- The light uses the latest unsmoothed engine speed in Drive, Grid and Trace. It goes dark when the sample is invalid or at least 350 ms old. A slow link can interrupt the cue. The tachometer marks the selected threshold in red.

BMVita uses a published reference where available. For example, the [2016–2019 F54 Cooper S and S ALL4](docs/mini-catalogue.md#shift-light) use 6,500 rpm. In Pulse mode the glow begins just above 5,200 rpm and reaches its fastest pulse at 6,500. The [BMW reference table](docs/bmw-catalogue.md#shift-light-sources) lists 34 variants with documented values. **SET RPM** means a reference is missing. The cue stays inactive until you enter a threshold.

The app cannot read the ECU's actual rev limiter or account for software tunes, temperature or gear. Check your vehicle's instruments and manual before choosing a threshold. The [2019 Clubman manual, page 136](https://www.miniusa.com/content/dam/mini/PDF/archiveownermanuals/MY19/2019_MINI_Clubman.pdf#page=136) explains the tachometer's red zone. Always follow the car's own warnings.

## Dashboard controls

| Control | Action |
| --- | --- |
| L / R or D-pad | Cycle the main gauge in Drive or Trace. Move the highlight in Grid. |
| Cross in Drive | Open Arrange. Choose a slot with L / R, a gauge with the D-pad and Cross to assign. Gauges already on the dashboard swap positions. |
| Cross in Grid or Trace | Return to Drive with the selected gauge in the center. |
| Square | Cycle Drive, Grid and Trace. Moving from Grid to Trace follows the highlighted gauge. |
| Triangle | Cycle Sunset, Glacier, Matcha, Arcade and Rally. In Garage, open the **Vita Settings** pop-up: Cross continues to Vita Settings and closes BMVita, Circle cancels. |
| Select | Reset highs and lows while keeping chart history. |
| Start | Open or leave Garage. To exit, choose **Quit BMVita** and confirm with Cross. |
| Circle | Leave Garage, cancel an edit or return to Drive. |
| Front touchscreen | Tap the view tabs, a side gauge to swap, the dial to arrange, a Grid tile to focus, or the connection status to open Garage. |

Set **Units** to US or metric in Garage. Under **Side gauges**, choose 12-second mini charts with a local scale or segmented bars on the dial scale. Trace shows the full scale and samples the displayed value five times a second. Missing readings leave gaps. The rate of fresh sensor readings depends on the adapter and ECU.

| Grid | Trace |
| --- | --- |
| ![Grid with all 17 gauges and the shift light shortcut](docs/grid.png) | ![Thirty-second sensor trace with low and peak readings](docs/trace.png) |

## All 17 gauges

The first ten are the original picks for a turbocharged daily driver. The last seven add engine speed, road speed and a closer look at airflow, ignition and fueling. The last column lists [standard OBD-II Mode 01 PIDs](https://www.csselectronics.com/pages/obd2-pid-table-on-board-diagnostics-j1979) in hexadecimal.

| Gauge | What it shows | PID |
| --- | --- | --- |
| Boost | Manifold pressure above or below local atmospheric pressure | 0B minus 33 |
| Oil temp | Engine oil temperature | 5C |
| Coolant | Engine coolant temperature | 05 |
| Intake | Intake air temperature | 0F |
| Voltage | Control module supply voltage | 42 |
| Load | Calculated engine load | 04 |
| Fuel rail | Fuel rail gauge pressure | 23 |
| Lambda | Measured wideband equivalence ratio, sensor 1 | 24 or 34 |
| Short trim | Immediate fuel correction, bank 1 | 06 |
| Long trim | Learned fuel correction, bank 1 | 07 |
| Tach | Engine speed in rpm | 0C |
| Speed | Vehicle speed in mph or km/h | 0D |
| Timing | Ignition advance for cylinder 1 | 0E |
| Throttle | Absolute throttle position | 11 |
| Airflow | Mass airflow in grams per second | 10 |
| Target | Commanded equivalence ratio for comparison with Lambda | 44 |
| Cat temp | Catalyst temperature, bank 1 sensor 1 | 3C |

Boost needs fresh values from **both** pressure sensors. BMVita never assumes sea-level pressure. The standard manifold sensor PID tops out at 255 kPa absolute. High boost can exceed that range. Gauge scales are display ranges and numerical readings can extend beyond them.

## Connect to ENET_WIFI

1. With the vehicle parked, connect your Wi-Fi ENET adapter and close other diagnostic clients. In **Vita Settings → Network → Wi-Fi Settings**, turn on Wi-Fi and save your adapter's `ENET_WIFI` network once. No internet connection is needed.
2. Launch BMVita with **On launch → Auto ENET_WIFI**. The app requests a saved connection if necessary, waits for that exact network name and looks for the vehicle gateway. If you are already in Simulator on the adapter network, set **Garage → Data source** to **ENET**.
3. Check **Grid**. **ENET connected** means at least one sensor replied. Dashes indicate missing or stale data. **Unavailable** means the controller reported no support for that reading. A failed connection never switches to simulated values.

The top of Garage shows the Wi-Fi network the Vita is on, or **Not connected**. This is only the network name. The status at the top right tells you whether the adapter answers. Characters the font does not have appear as `?`.

BMVita checks the name before it looks for the car, so it does not search your home Wi-Fi or a public network for one. **Auto ENET_WIFI** accepts only `ENET_WIFI`. Setting **Data source** to **ENET** also accepts names that begin with `ENET_WIFI_`. If your adapter uses another name, connect to it, enter its address under **Gateway IP**, then set **Data source** to **ENET**. A gateway address you enter yourself is used on whichever network the Vita is on, so check the name first.

The [Vita favors the strongest saved network](https://manuals.playstation.net/document/en/psvita/settings/wifi.html). If it stays on home Wi-Fi, press **Triangle** in Garage, then **Cross** to go to Vita Settings. Open **Network → Wi-Fi Settings**, select your adapter and open BMVita again. BMVita leaves your Wi-Fi profiles alone. For a known local gateway address, edit **Garage → Gateway IP** while in Simulator. The initial address is an example.

![Pop-up in Garage with Open Vita Settings and Cancel buttons](docs/vita-settings.png)

The client only requests current sensor data and support information over BMW ENET. It has no coding, fault-clearing or actuator functions. Bluetooth OBD adapters are unsupported. Some gateways or engines may require BMW-specific requests. See the [parked test guide](docs/parked-test.md) for network options, status messages and the local reports in `ux0:data/BMVita/enet.log` and `enet-previous.log`.

## Build from source

Use CMake 3.16 or newer, C++17 and [VitaSDK](https://vitasdk.org/). The Vita target uses the SDK's system libraries, the bundled fonts and a software renderer. No SDL library is needed on the console.

```sh
export VITASDK=/path/to/vitasdk
export PATH="$VITASDK/bin:$PATH"
cmake -S . -B build-vita -DCMAKE_BUILD_TYPE=Release
cmake --build build-vita --parallel
python3 tools/verify_vpk.py build-vita/BMVita-0.3.2.vpk
```

The verifier checks the archive, metadata, native executable signature, LiveArea structure, fonts, licenses and artwork. It cannot confirm booting on a console.

### Offline tests and preview

```sh
cmake -S . -B build-host -DBMVITA_HOST=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-host --parallel
ctest --test-dir build-host --output-on-failure
```

For CMake before 3.20, run `ctest --output-on-failure` inside `build-host`. The offline tests cover gauge math and scheduling, profile migration and recovery, controls, shift cues and simulated ENET traffic. The host transport never sends network traffic. Optional SDL2 preview and libpng captures run from the project root.

```sh
cmake -S . -B build-host -DBMVITA_HOST=ON -DBMVITA_PREVIEW=ON -DBMVITA_CAPTURES=ON
cmake --build build-host --parallel
./build-host/capture
./build-host/preview
```

`capture` writes the screenshots in `docs/`. `record` runs scripted button presses and writes raw frames for a video encoder. Scenes are `tour`, `drive`, `views`, `arrange`, `themes`, `garage` and `shift`.

```sh
./build-host/record tour | ffmpeg -f rawvideo -pix_fmt rgba -s 960x544 -r 30 -i - \
  -c:v libx264 -crf 17 -pix_fmt yuv420p -movflags +faststart docs/media/demo.mp4
```

Use arrows, X/O/S/T, Q/E, Enter and Backspace for the D-pad, face buttons, shoulders, Start and Select. Click to tap, hold Space or Z for full or idle throttle, and press Escape to close. The desktop preview runs in memory.

The app icon, LiveArea artwork and Garage illustrations ship in `assets/`. To regenerate them, install Cairo with FreeType and libpng, then run these commands from the repository root.

```sh
c++ -std=c++17 -O2 tools/make_livearea.cpp src/vehicle.cpp $(pkg-config --libs --cflags cairo-ft libpng) -o build-host/livearea
./build-host/livearea
```

Car shapes are in [car_designs.inc](tools/car_designs.inc). Run `./build-host/livearea cars` to redraw only the cars.

## Design and dependencies

* [Telemetry](src/telemetry.cpp) decodes [standard OBD-II PIDs](https://www.csselectronics.com/pages/obd2-pid-table-on-board-diagnostics-j1979), prioritizes the selected channel, backs off on missing replies and expires old samples.
* [Transport](src/transport.cpp) implements a bounded, read-only BMW HSFZ client. [EdiabasLib](https://github.com/uholeschak/ediabaslib/blob/master/EdiabasLib/EdiabasLib/EdInterfaceEnet.cs) and [HSFZ packet examples](https://github.com/rawmind0/rawenet/blob/master/docs/hsfz-protocol.md) informed discovery and framing. Standard Mode 01 over this path remains experimental. When disconnected, BMVita uses the [VitaSDK connection manager request](https://github.com/vitasdk/vita-headers/blob/master/include/psp2/net/net_syscalls.h#L51) and watches [NetCtl](https://github.com/vitasdk/vita-headers/blob/master/include/psp2/net/netctl.h) for a confirmed association.
* [Garage](src/garage.cpp) handles vehicle selection and shift preferences. [Settings](src/settings.cpp) saves the profiles together and recovers from interrupted writes. [Shift light](src/shift.cpp) draws the screen-edge cue.
* [Dashboard](src/dashboard.cpp) keeps simulated and live readings separate. [Instruments](src/instruments.cpp) and [Paint](src/paint.cpp) share the native and desktop rendering code.
* [Barlow and Barlow Condensed](https://github.com/jpt/barlow) ship under the [SIL Open Font License](assets/barlow-OFL.txt). [stb_truetype](third_party/stb_truetype.h) includes its license options. Only the bundled trusted fonts are loaded.

## License and disclaimer

BMVita is released under the [MIT License](LICENSE). The bundled fonts and stb_truetype keep their own licenses, listed above.

**BMVita is an unofficial fan project. It is not affiliated with, endorsed by or sponsored by BMW, MINI or Sony.** BMW, MINI, PlayStation and PS Vita are trademarks of their respective owners and are used here only to describe compatibility.

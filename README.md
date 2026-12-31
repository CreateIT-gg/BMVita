# BMVita

A standalone PS Vita instrument panel for a 2019 MINI Cooper S. Put boost in the center, tap a side gauge to swap it in, or follow one sensor across a 30-second trace. Everything runs on the Vita. No phone, Android Auto, Vita Auto plugin, server or account is required.

[Download the 0.2.1 preview](https://github.com/CreateIT-gg/BMVita/releases/tag/v0.2.1) · [Parked test guide](docs/parked-test.md) · [Build from source](#build-from-source)

![BMVita Drive view with simulator readings and the Sunset palette](docs/drive.png)

**New in 0.2.1 — OLED redesign.** A true black background, a glowing continuous dial, larger fixed-width numbers and more vivid themes. The needle, bars, highlights and charts now move smoothly. Numerical readings are never smoothed, and gauges still go blank as soon as data is lost. Controls, settings and connection behavior are unchanged.

**Since 0.2.0 — automatic ENET startup.** Save `ENET_WIFI` once in Vita Wi-Fi Settings. With Wi-Fi on, launch BMVita and it will request a saved network connection if needed, wait for the exact SSID, find the adapter and start reading the engine automatically. Missing readings stay blank. An upgrade from 0.1.0 keeps your gauge layout and enables automatic startup.

The [Vita chooses the strongest saved access point](https://manuals.playstation.net/document/en/psvita/settings/wifi.html). If it stays on home Wi-Fi, press **Start** and then **Triangle** in Garage to open Vita Settings and pick `ENET_WIFI`. The app leaves your saved networks alone. To stay offline on future launches, select **Garage → On launch → Simulator**.

The screenshots show simulated data from the same 960×544 renderer as the VPK. The native package builds and the offline tests pass. Automatic association on real Vita hardware, the adapter's response and individual live signals on a MINI remain unverified.

## Ten gauges for the Cooper S

These are ranked by usefulness for a turbocharged daily driver, with priority given to readings that lack a dedicated numerical gauge on the standard cluster. Equipment varies. The [2019 MINI Hardtop manual, pages 128–129](https://www.miniusa.com/content/dam/mini/PDF/archiveownermanuals/MY19/2019_MINI_2Door4Door_wMINIConnected.pdf#page=128) describes a temperature indicator and warnings. Here oil and coolant get separate numerical readings and histories. Speed, RPM and fuel level are left to the factory cluster.

| Rank | Gauge | Why it earns a slot | Mode 01 PID, hex |
| ---: | --- | --- | --- |
| 1 | Boost / vacuum | See how manifold pressure changes relative to local air pressure. | 0B minus 33 |
| 2 | Oil temperature | Track oil warm-up and heat after sustained load. | 5C |
| 3 | Coolant temperature | Compare the cooling cycle with the slower oil warm-up. | 05 |
| 4 | Intake air temperature | See heat soak after a stop and recovery with airflow. | 0F |
| 5 | Module voltage | Watch the electrical supply under changing loads. | 42 |
| 6 | Calculated engine load | Put changes in boost and fueling in context. | 04 |
| 7 | Fuel rail pressure | Follow direct-injection rail gauge pressure as demand changes. | 23 |
| 8 | Lambda | See the first wideband sensor's reported mixture ratio. | 24 or 34 |
| 9 | Short-term fuel trim | See immediate bank 1 fueling corrections. | 06 |
| 10 | Long-term fuel trim | Compare learned bank 1 corrections over time. | 07 |

Gauge availability depends on the engine controller. Boost requires fresh readings from **both** pressure sensors. The app never assumes sea-level pressure. Standard MAP has a 255 kPa absolute ceiling, so high boost can exceed what this PID can measure. Colors are decorative, and the outer dial and chart ranges are visual scales. They do not define safe operating limits. Numerical values can exceed the scale. Continue to follow the car's instruments and warnings.

## Install and play

1. Copy `BMVita.vpk` from the release to `ux0:VPK/BMVita.vpk` with VitaShell. Create the folder if needed.
2. Exit USB mode, open the VPK in VitaShell and install it. Look for the orange needle icon. The title ID is `BMVITA001` and Vita package version is `00.21`.
3. With the vehicle parked, join `ENET_WIFI` in Vita Wi-Fi Settings once. Leave Wi-Fi on. Launch BMVita. If you saved the network before, just launch the app. See the [parked test guide](docs/parked-test.md) for the connection status and troubleshooting.
4. Press **Start** for Garage. **Data source → Use simulator** stops the current session and lets you try the gauges offline. Push the left stick up for more throttle and down for less. Center it to resume the automatic cycle.
5. Adjust **On launch** separately to set the next launch mode. Choose Sunset, Glacier, Matcha, Arcade or Rally. Set US or metric units and choose mini charts or segmented bars. Preferences persist in `ux0:data/BMVita/settings.ini` with a backup. No system plugin, configuration edit or reboot is required.

| Control | Action |
| --- | --- |
| L / R or D-pad | Change the main gauge in Drive or Trace. Move the highlight in Grid. |
| Cross | In Drive, choose a slot with L / R, select one of ten gauges with the D-pad, then Cross to assign. An existing gauge swaps positions. In Grid, focus the selected gauge. |
| Square | Cycle Drive, Grid and Trace. Grid opens the selected gauge in Trace. |
| Triangle | Change the color theme on the dashboard. In Garage, open Vita Settings. |
| Select | Reset highs and lows, keeping the trace. |
| Start / Circle | Open Garage or leave it. Circle also cancels edits and returns to Drive. |
| Front touchscreen | Tap a side gauge to swap with the center, tap the dial to arrange, or use the tabs, grid and Garage rows. |

Mini charts show roughly 12 seconds on a local scale. Trace uses the full gauge scale and samples the last displayed reading five times per second. The actual rate of new sensor readings depends on the adapter and ECU. Missing readings leave gaps.

![Grid view of all ten gauges in Glacier](docs/grid.png)
![Boost trace in Matcha](docs/trace.png)
![Garage with local preferences and ENET controls](docs/garage.png)

## Build from source

Use CMake 3.16 or newer, C++17 and [VitaSDK](https://vitasdk.org/). The Vita target uses the SDK's system libraries, the bundled fonts and a software renderer. No SDL library is needed on the console.

```sh
export VITASDK=/path/to/vitasdk
export PATH="$VITASDK/bin:$PATH"
cmake -S . -B build-vita -DCMAKE_BUILD_TYPE=Release
cmake --build build-vita --parallel
python3 tools/verify_vpk.py build-vita/BMVita.vpk
```

The verifier checks the archive, metadata, native executable signature, LiveArea structure, fonts, licenses and artwork. It cannot confirm booting on a console.

### Offline tests and preview

```sh
cmake -S . -B build-host -DBMVITA_HOST=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-host --parallel
ctest --test-dir build-host --output-on-failure
```

For CMake before 3.20, run `ctest --output-on-failure` inside `build-host`. Tests cover the gauge math and scheduling, saved settings and recovery, controls, and simulated ENET packets through to the rendered grid. The host transport never sends network traffic. Optional SDL2 preview and libpng captures run from the project root.

```sh
cmake -S . -B build-host -DBMVITA_HOST=ON -DBMVITA_PREVIEW=ON -DBMVITA_CAPTURES=ON
cmake --build build-host --parallel
./build-host/capture
./build-host/preview
```

Use arrows, X/O/S/T, Q/E, Enter and Backspace for the D-pad, face buttons, shoulders, Start and Select. Click to tap, hold Space or Z for full or idle throttle, and press Escape to close. The desktop preview runs in memory.

The original bubble and LiveArea artwork are checked in. To regenerate them and the Garage illustration, install Cairo with FreeType and libpng, then run from the repository root.

```sh
c++ -std=c++17 -O2 tools/make_livearea.cpp $(pkg-config --libs --cflags cairo-ft libpng) -o build-host/livearea
./build-host/livearea
```

## Design and dependencies

* [Telemetry](src/telemetry.cpp) decodes [standard OBD-II PIDs](https://www.csselectronics.com/pages/obd2-pid-table-on-board-diagnostics-j1979), prioritizes the selected channel, backs off on missing replies and expires old samples.
* [Transport](src/transport.cpp) implements a bounded, read-only BMW HSFZ client. [EdiabasLib](https://github.com/uholeschak/ediabaslib/blob/master/EdiabasLib/EdiabasLib/EdInterfaceEnet.cs) and [HSFZ packet examples](https://github.com/rawmind0/rawenet/blob/master/docs/hsfz-protocol.md) informed discovery and framing. Standard Mode 01 over this path remains experimental. When disconnected, BMVita uses the [VitaSDK connection manager request](https://github.com/vitasdk/vita-headers/blob/master/include/psp2/net/net_syscalls.h#L51) and watches [NetCtl](https://github.com/vitasdk/vita-headers/blob/master/include/psp2/net/netctl.h) for a confirmed association.
* [Dashboard](src/dashboard.cpp) keeps simulated and live readings separate. [Instruments](src/instruments.cpp) and [Paint](src/paint.cpp) share the native and desktop rendering code.
* [Barlow and Barlow Condensed](https://github.com/jpt/barlow) ship under the [SIL Open Font License](assets/barlow-OFL.txt). [stb_truetype](third_party/stb_truetype.h) includes its license options. Only the bundled trusted fonts are loaded.

BMVita is an independent homebrew project. BMW, MINI and PlayStation are trademarks of their respective owners.

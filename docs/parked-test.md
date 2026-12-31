# Automatic ENET startup · parked test

**Target setup** — Homebrew-enabled PS Vita PCH-1101 on 3.65, 2019 MINI Cooper S Clubman (F54), generic RJ45 / Wi-Fi ENET adapter broadcasting the open network `ENET_WIFI`. Version 0.3.2 still needs a hardware test. This update can begin read-only requests as soon as BMVita opens. Avoid running it during vehicle programming or coding.

## Save the adapter once

1. Park, connect your adapter according to its instructions and make sure the vehicle is awake for diagnostics. Close other diagnostic clients.
2. On the Vita, open **Settings → Network → Wi-Fi Settings**, turn on Wi-Fi and select your own `ENET_WIFI` access point. Skip this step if it is already saved. The adapter does not need internet access.
3. Launch BMVita with **On launch** set to **Auto ENET_WIFI**, the default for new installations and upgrades from 0.1.0. Do not press any buttons. Look for **Finding ENET**, **Checking sensors** and **ENET connected**. Some states may pass quickly.
4. Use **Grid** to check individual readings. Dashes mean BMVita has no fresh value. Compare readings against a trusted instrument before relying on them. A stationary test is enough to evaluate connectivity.

## Check the new gauges and shift light

With the car stationary, open Grid and check which of the seven new channels have data. Speed can show zero and RPM can be zero with the engine stopped. The catalyst temperature and commanded mixture channels depend on ECU support. The local report lists the names of responding channels.

Set **Garage → Data source** to **Simulator** to try the shift light. In Garage press **R**, check the selected redline and choose **Pulse**. Press **Start** to save and **Circle** to return to the dashboard. Confirm **SIMULATOR** at the top, then push the left stick up. The edge should pulse slowly in yellow, quicken through orange to red, then pulse fast at the redline. Release the stick to resume the demo. No engine revving is needed.

## Test the next launch

Quit from Garage, then launch BMVita again without opening Settings. If the Vita is disconnected, BMVita requests a saved-profile connection on launch and at most once every 15 seconds while offline. It waits if the adapter comes up late. It never creates a profile or turns on the Wi-Fi radio. The [Vita selects among saved networks by signal strength](https://manuals.playstation.net/document/en/psvita/settings/wifi.html). It can remain on a nearby home network. BMVita does not disconnect it or change your other profiles.

If you see **Switch to ENET_WIFI**, press Triangle in Garage, then Cross to continue to Vita Settings. Accept the system prompt to close BMVita if it appears. Open Network → Wi-Fi Settings and select the adapter, then open BMVita again. A launch using Auto ENET_WIFI requires the exact, case-sensitive SSID before discovery or a connection to a saved gateway IP. A network name alone cannot authenticate an open hotspot. Use your own adapter.

Setting **Data source** to **Simulator** stops the current network session. **On launch → Simulator** sets future launches to stay offline. These are separate controls. To end the test, quit the app and disconnect the adapter when finished.

## Status guide

| Display | Meaning | Next check |
| --- | --- | --- |
| Waiting for ENET_WIFI / Joining Wi-Fi | Waiting for the Vita connection manager. | Confirm Wi-Fi is on and the adapter is powered and saved. |
| Switch to ENET_WIFI | The Vita selected a different network. | Press Triangle in Garage, then Cross. Choose the adapter in Vita Settings, then reopen BMVita. |
| No ENET reply / ENET unavailable | No recognized gateway response or a failed socket connection. | Allow time for the vehicle to wake up. Try a manual gateway only if you know its address. |
| No sensor reply / Mode 01 unsupported | The engine did not answer these standard reads or declined the service. | Save the report. BMW-specific sensor mappings may be required. |
| ENET connected | At least one sensor request got a valid reply. | Check the individual gauges. Boost requires fresh manifold and ambient pressures. |
| Dashes / unavailable | Missing, stale or explicitly unsupported data. | A lost session invalidates readings immediately. No sample values are substituted. |
| Simulator | No active vehicle session. | Use Garage to change the data source or the next launch mode. |

## Connection details

BMVita sends a standard HSFZ identification request on UDP 6811, then connects to the responding local gateway on TCP 6801. It addresses the engine at 0x12 from tester 0xF4. These are assumptions to validate on the target vehicle. Transient failures in an automatic session retry with increasing delays capped at 30 seconds. Explicit refusals, unsupported Mode 01 or no supported sensors stop polling. Quit or switch to the simulator to cancel at any time.

**Manual addressing** is for a known local vehicle gateway. In Simulator, open Garage → Gateway IP. Use Left / Right to move between octets, Up / Down to change a value, L / R for steps of ten, then Cross to save or Circle to cancel. The initial address is an example. The Wi-Fi router address may differ from the vehicle gateway. Set ENET discovery back to Automatic to use gateway discovery again.

A session started by switching **Data source** to **ENET** retains the original behavior. It permits `ENET_WIFI_` variants for discovery, or a manually entered private or link-local gateway on the currently connected Wi-Fi. Check the network before starting manually. Explicit sessions have a 12-second Wi-Fi wait and up to two retries. Automatic launches always check for the exact name, even with a manual IP.

The app requests only allowlisted current-data PIDs and supported-PID maps and answers transport keepalives. It does not provide coding, actuator control, fault clearing, arbitrary commands or Bluetooth adapter support.

## Reports

Each session writes `ux0:data/BMVita/enet.log` and keeps one previous report at `ux0:data/BMVita/enet-previous.log`. Save the relevant file before another test. Each report is capped at 64 status entries and records elapsed time, startup mode, discovery method, status changes, connection request results and names of gauges seen. It omits the VIN, SSID, network addresses, raw packets and sensor values. Preferences are stored separately and can include a manually configured private gateway address.

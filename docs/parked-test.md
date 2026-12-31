# First parked test

**Target equipment** — Homebrew-enabled PS Vita PCH-1101 on 3.65, 2019 MINI Cooper S, generic RJ45 / Wi-Fi ENET adapter broadcasting the open network `ENET_WIFI`. This is the planned test configuration. Physical testing is pending.

## First launch

1. With the car parked, start BMVita in **Simulator**. Check the left stick, shoulder buttons, touchscreen and all three views.
2. Change a color and a side gauge, leave Garage, then use **Start → Quit BMVita → Cross** and confirm. Reopen it and check that both preferences persisted. It should still say **Simulator**.
3. Use the adapter according to its instructions. In the Vita's Wi-Fi settings, join the adapter's **ENET_WIFI** network. No internet connection or phone is needed. Use only your own adapter. Close other diagnostic clients. Do not use BMVita during vehicle programming or coding.
4. With the vehicle awake for diagnostics, open BMVita and press **Start → Data source → Cross**. Leave **ENET discovery** on **Automatic** first. Simulated values, peaks and history are cleared immediately.
5. Watch the upper-right status. Use **Grid** to see which readings arrive. Check the readings against a trusted instrument before relying on them. Do not attempt a boost run to test connectivity.
6. Return to the simulator or quit to stop the session. Disconnect the open Wi-Fi adapter when finished. Save `ux0:data/BMVita/enet.log` before a second ENET attempt. A new attempt replaces the report.

## Interpreting the result

| Display | What it establishes | Next check |
| --- | --- | --- |
| Simulator | No vehicle connection is active. | Use Garage to start ENET. |
| Join ENET_WIFI | The expected Wi-Fi connection was unavailable. | Check the Vita's connection and SSID. |
| No ENET reply | The adapter did not return a recognized discovery response. | Check that the vehicle is awake. If the gateway IP is documented, try manual discovery. |
| ENET unavailable | Socket setup or connection failed. | Confirm the gateway and whether the adapter passes TCP 6801. |
| No sensor reply / Mode 01 unsupported | The engine did not answer the requested standard reads, or declined this service. | Save the report. BMW-specific read mappings may be required. |
| ENET connected | At least one sensor request received a valid response. | Check individual gauges. A connection does not imply support for all ten. |
| Dashes / unavailable | A signal is missing, stale or explicitly unsupported. | Boost requires both manifold and ambient pressure. No synthetic value replaces missing live data. |

Automatic discovery uses a standard HSFZ identification request on UDP 6811 on `ENET_WIFI` or an `ENET_WIFI_` suffixed network. The app connects to the responding local gateway over TCP 6801. It requests the engine at logical address 0x12 from tester 0xF4. These are assumptions to validate with the target vehicle. Two delayed retries are allowed after an unsuccessful connection. To retry manually, return to Simulator and select Connect to ENET again.

**Manual addressing** is for a known local vehicle gateway. In Simulator, open Garage → Gateway IP. Use Left / Right to move between octets, Up / Down to change a value, L / R for steps of ten, then Cross to save or Circle to cancel. The initial address is an example. Never assume the Wi-Fi router address is the vehicle gateway. Manual mode skips the SSID check and only accepts private or link-local IPv4 addresses. Set ENET discovery back to Automatic to restore the network name check.

The app only requests allowlisted current-data PIDs and supported-PID maps. It handles transport keepalives. There is no vehicle coding, actuator control, fault clearing, raw command console or Bluetooth adapter support. The iCar Pro 2S is outside the first build.

The local report contains elapsed milliseconds, automatic/manual selection, status changes and the names of gauges that have produced a reading. It is capped at 64 entries. It omits the VIN, network addresses, raw messages and readings. Preferences are stored separately and can include a manually configured private address.

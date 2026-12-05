# FNIRSI TMP-610S Arduino library

Read a FNIRSI TMP-610S multimeter directly from an ESP32 using Arduino and Bluetooth LE. The library implements the meter handshake, frame acknowledgements and CRC, measurement decoding, function and range selection, HOLD, and REL.

## Install and try

1. Install the **esp32 by Espressif Systems** board package and **NimBLE-Arduino 2.x** in the Arduino IDE.
2. Install this repository as an Arduino library. Download the [repository ZIP](https://github.com/Vampir8/tmp610s-arduino/archive/refs/heads/main.zip) and use **Sketch → Include Library → Add .ZIP Library**.
3. Open [ReadMeter](examples/ReadMeter/ReadMeter.ino), select your BLE-capable ESP32 board, and upload the sketch.
4. Put the TMP-610S in multimeter mode. Disconnect the phone app, MCP client, or web viewer so the ESP32 can connect.
5. Open Serial Monitor at 115200 baud. The example reconnects when the BLE connection drops.

ESP32 family boards require BLE support. ESP32-S2 and ESP8266 lack BLE. The automated build targets the standard ESP32 Arduino board. A physical ESP32-to-meter test is pending. The BLE frames used here were previously observed on a physical TMP-610S with the desktop driver. TMP-600 compatibility is unverified.

## API

| API | Behavior |
|---|---|
| `connect(scanMs = 5000, name = "TMP-610S")` | Scans by exact advertised name, connects, subscribes, and starts the meter session. |
| `connected()` / `disconnect()` | Queries or closes the BLE link. |
| `read(Reading&)` | Services BLE notifications and returns the newest available reading once. Call regularly from `loop()`. |
| `poll()` | Handles available frames without consuming the newest reading. |
| `setMode(function, range)` | Sets the measurement function and range. Use `tmp610s::Auto`, `tmp610s::AutoPlus`, or a supported manual index 0–6. |
| `setHold(enabled)` / `setRelative(enabled)` | Sends a HOLD or REL command and returns whether the meter acknowledged it. |

Use the API from a single Arduino task. `Reading` includes the function, configured range, active range, value in display units, decimal count, unit code, and overload flag. `Reading::unit()` uses ASCII unit labels for Serial Monitor. Unknown unit codes return `?`. The library covers multimeter readings and controls. Check the probe connections before changing measurement function.

## Related repositories

- [TMP-610S MCP](https://github.com/Vampir8/tmp610s-mcp) for MCP clients and the [BLE protocol notes](https://github.com/Vampir8/tmp610s-mcp/blob/main/PROTOCOL.md).
- [TMP-610S Viewer](https://github.com/Vampir8/tmp610s-viewer) for the web dashboard and OBS.
- [fnirsi-remote](https://gitlab.com/geckopebble/fnirsi-remote) for the upstream protocol research and Python driver.

# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

ESP32 fermentation temperature controller (PlatformIO, Arduino framework). A DS18B20 probe is read, a cooling and a heating relay are switched with hysteresis around a target temperature, and state is shown on an ST7789 TFT and a WiFi web UI. See the [README](README.md#building) for the host relay regression test.

## Commands

```bash
pio run                          # build (env: esp32dev)
pio run --target upload          # flash; platformio.ini uses upload_protocol=espota to a fixed IP (upload_port)
pio device monitor               # serial at 115200 with exception decoder
```

- Uploads are OTA by default. For first flash or when the device is unreachable, override with e.g. `--upload-port COMx` and `upload_protocol = esptool` in platformio.ini.
- PlatformIO embeds `data/index.html` in the firmware. A firmware upload updates the web UI too.
- `test-data/*.json` (1h/6h/24h) are sample `/history` payloads, useful for developing the UI without hardware.

## Architecture

`src/main.cpp` owns global instances of three classes and a cooperative `loop()` (no RTOS tasks of its own):

- `TemperatureController` — DS18B20 reads, relay control, target temp persisted via `Preferences` (NVS, namespace `temp_ctrl`), and a 24h ring buffer of temperature/relay-state history (`HISTORY_COUNT`, downsampled to `HISTORY_POINTS` for the web). Pins, hysteresis, target range and history sizes are `#define`s in `TemperatureController.h`.
- `DisplayController` — draws to the TFT via TFT_eSPI; takes a `TemperatureController&` and is refreshed from `loop()` with `update(temp, ip, wifiConnected)`.
- `WebServerManager` — ESPAsyncWebServer on port 80; embedded web UI plus JSON endpoints `/set_temp` (GET), `/status`, `/history`.

`loop()` checks for WiFi reconnection periodically and samples the sensor every `TEMP_READ_INTERVAL`. It evaluates the relays, updates the display and logs to serial after each sample. A web target change also evaluates the relays using the latest sample. The loop services ArduinoOTA and the web server. WiFi connect/disconnect arrive via `WiFi.onEvent` callbacks that flip `wifiConnected` and notify the web server. After connecting, setup starts mDNS (`fermentation.local`) and ArduinoOTA.

## Gotchas

- **Relays are active-low**: `LOW` energizes, `HIGH` is off (initialised to `HIGH` in `begin()`).
- **TFT config is in `platformio.ini` build flags** (`-DUSER_SETUP_LOADED`, ST7789 170x320, pins), not `src/User_Setup.h`. Change display pins/driver there. The README's ST7735/128x160 and TFT pin table are outdated.
- **README pin table is also stale for relays**: code uses DS18B20=GPIO21, cooling=22, heating=27 (`TemperatureController.h` is the source of truth).
- Sensor readings run every two seconds. History records a reading every 60 seconds (`HISTORY_COUNT` = 24*60).
- WiFi SSID/password are hardcoded in `src/main.cpp` (and currently committed to the working tree); the AP fallback is commented out.
- `build_type = debug` and `CORE_DEBUG_LEVEL=3` are set.

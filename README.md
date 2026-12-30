# Fermentation Temperature Controller

ESP32-based fermentation temperature controller with WiFi web interface and LCD display.

## Hardware

- **MCU**: SparkFun ESP32 Board (or compatible ESP32 DevKit)
- **Display**: 1.9" ST7735 SPI LCD (128x160)
- **Temperature Sensor**: DS18B20 (waterproof probe recommended)
- **Relays**: 2x relay modules (cooling + heating)

## Pin Connections

| Component | Pin | GPIO |
|-----------|-----|------|
| DS18B20 Data | Data | GPIO 21 |
| Cooling Relay | IN | GPIO 22 |
| Heating Relay | IN | GPIO 27 |
| LCD CS | CS | GPIO 5 |
| LCD DC | D/C | GPIO 16 |
| LCD RST | RST | GPIO 4 |
| LCD MOSI | MOSI | GPIO 19 |
| LCD SCLK | SCLK | GPIO 18 |

## Features

- Real-time temperature monitoring with DS18B20
- Hysteresis-based heating/cooling control
- WiFi web interface for remote temperature setting
- Persistent target temperature storage ( survives power cycles)
- Color-coded LCD display showing current/target temperature
- Relay status indicators on both LCD and web interface

## Setup

1. Edit `src/main.cpp` and update WiFi credentials:
   ```cpp
   const char* WIFI_SSID = "your_wifi_ssid";
   const char* WIFI_PASSWORD = "your_wifi_password";
   ```

2. Update board type in `platformio.ini` if using a specific SparkFun board:
   ```ini
   board = sparkfun_esp32_thing_plus
   ```

3. Build and upload:
   ```bash
   pio run --target upload
   ```

4. Find the device IP address from serial monitor or router

5. Open a browser and navigate to the IP address

## Web Interface

Access the web interface at `http://<device-ip>` to:
- View current and target temperature
- Adjust target temperature with +/- buttons
- See cooling/heating status

## LCD Display

The LCD shows:
- Current temperature (large, color-coded)
- Target temperature
- Cooling/Heating status indicators
- WiFi IP address
- System status

## Temperature Range

- **Minimum**: 0°C (41°F)
- **Maximum**: 30°C (86°F)
- **Default**: 20°C (68°F)
- **Hysteresis**: 0.3°C (prevents relay chatter)

## Heating pulses

The heater starts more than 0.3 °C below target. Short runs near the target
allow residual heat to reach the probe during the shared 10-minute rest.

| Degrees below target at startup | Maximum heating time |
| --- | --- |
| More than 2 °C | Heat continuously until the gap reaches 2 °C, then rest |
| More than 1 through 2 °C | 4 minutes |
| More than 0.5 through 1 °C | 2 minutes |
| More than 0.3 through 0.5 °C | 90 seconds |

Each reading can shorten the current pulse, measured from its original start.
A colder reading cannot extend it. Heating still stops early within 0.2 °C
of target. After the rest the controller checks demand again. Cooling uses
the original temperature thresholds without a pulse limit.

These are initial estimates. Compare peaks and cooling starts over a day at
a steady target before tuning the limits. Use `/history?hours=4` for one-minute
samples as the 24-hour view can miss short pulses.

## Relay timing and alerts

Heating and cooling share a 10-minute rest after either output switches off.
The same delay applies at boot. Changing the target clears an existing pause
for troubleshooting, including the pause before a retry. There is no separate
compressor lockout. Respect the equipment's minimum off time when testing.

Short heating pulses do not accumulate time toward the relay alert.
Every 30 minutes of continuous operation, the controller checks whether the
temperature moved at least 0.25 °C in the wrong direction and is at least
0.5 °C from the target. If so, it sends an ntfy alert and pauses both outputs.
It retries once after the rest only if demand persists. Another bad window
sends a warning and leaves normal thermostat control in charge. A flat
temperature does not trigger a retry. The display shows commanded relay
states and cannot confirm that a contact closed.

## Dependencies

- TFT_eSPI - LCD display library
- OneWire - DS18B20 communication
- DallasTemperature - DS18B20 driver
- ESPAsyncWebServer - Web server
- ArduinoJson - JSON handling

## Tests

Run the relay tests locally with a C++11 compiler. No ESP32 is needed.

```bash
g++ -std=c++11 -Wall -Wextra -Werror tests/relay_control.cpp -o relay_test
./relay_test
```

Pull requests targeting `main` run these tests and compile the ESP32 firmware
without uploading it.

## Deployment

Pushes to `main` that change `src/`, `data/index.html` or `platformio.ini` run
the relay tests again. Only passing runs trigger
[Deploy fermentation controller](https://github.com/snaggedagge/home-deploy/actions/workflows/fermentation.yml).
The local runner uploads the firmware and embedded web UI together over Wi-Fi.
The controller restarts on upload. Use **Run workflow** on `main` to redeploy manually.

The trigger uses the `HOMESERVER_TOKEN` repository secret with Actions write access
to `snaggedagge/home-deploy`.

## Building

```bash
# Install PlatformIO if not already installed
pip install platformio

# Build the project
pio run

# Upload to device
pio run --target upload

# Monitor serial output
pio device monitor
```

## License

MIT License

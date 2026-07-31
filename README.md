# Home Automation — ESP32 Brain

This repository contains firmware for an ESP32-based home automation controller. The device manages relays, touch inputs, environmental sensors, 433MHz RF output, Wi-Fi with captive portal configuration, a web dashboard, and energy logging to LittleFS.

## Key Features

- Controls 6 relays
- Reads 6 TTP223 capacitive touch inputs
- Monitors voltage and current with ZMPT101B and ZMCT103 sensors
- Reads temperature and humidity from a DHT11 sensor
- Transmits 433MHz RF signals for fan control
- Wi-Fi connectivity with captive portal setup
- Web-based dashboard and configuration portal
- Hourly CSV logging to LittleFS
- Optional DS3231 RTC support
- One-way UART feed for an attached Arduino TFT display

## Project Layout

- `platformio.ini` — build configuration and library dependencies
- `src/` — application source code
- `include/` — project headers
- `lib/` — third-party libraries and custom vendored library support
- `test/` — test files and documentation

## Build Requirements

- PlatformIO
- ESP32 development board (`esp32dev`)
- Arduino framework

## PlatformIO Instructions

1. Open this folder in VS Code.
2. Install the PlatformIO extension if needed.
3. Build the project:

   ```sh
   pio run
   ```

4. Upload firmware to the ESP32:

   ```sh
   pio run --target upload
   ```

5. Monitor serial output:

   ```sh
   pio device monitor
   ```

## Notes

- The project uses the `min_spiffs.csv` partition table to preserve about 190KB for LittleFS.
- The captive portal implementation is in `src/net.cpp`; it does not depend on `ESPAsync_WiFiManager`.
- If you need an offline build, remove the `lib_deps` block from `platformio.ini` and place required libraries in `lib/`.

## Dependencies

Libraries are managed by PlatformIO and include:

- esphome/AsyncTCP-esphome
- esphome/ESPAsyncWebServer-esphome
- bblanchon/ArduinoJson
- adafruit/DHT sensor library
- adafruit/Adafruit Unified Sensor
- sui77/rc-switch
- adafruit/RTClib

## License

This repository does not include a license file. Add one if you want to clarify reuse terms.

# radar-gate-calibrator

A web-based calibration tool for the **RD-03 (24 GHz mmWave) presence radar** module.
It runs on an **ESP32-S3**, exposes a small Wi-Fi web page, and lets you drive the
radar's serial command interface — most importantly the **automatic threshold
generation** command (`0x0009`).

## Features

- Connects the RD-03 via UART and forwards the interaction to a web page
- Enter / exit the radar's **configuration mode**
- Read the current parameter set (distance gates, disappear delay, thresholds)
- **Auto-generate thresholds** with three user-tunable coefficients:
  - motion trigger gate coefficient
  - motion hold gate coefficient
  - micro-motion hold gate coefficient
- Write the parameters back and persist them on the module
- Live serial monitor in the browser: every UART byte shown both as HEX and as text

## Hardware

| Board        | Target device            |
|--------------|--------------------------|
| MCU board    | Espressif ESP32-S3-DevKitM-1 |
| Radar module | AnXinke / Ai-Thinker RD-03 (24 GHz human-presence sensor) |

Wiring:

| ESP32-S3 | RD-03 |
|----------|-------|
| UART TX   | RXD   |
| UART RX   | TXD   |
| 3V3       | VCC   |
| GND       | GND   |

## Project structure

## Build & flash

This is a PlatformIO project.

```powershell
# from the project root
pio run              # build
pio run -t upload    # flash (defaults to COM10; adjust upload_port in platformio.ini)
pio device monitor   # serial monitor, 115200 baud
```

You can also just open the project folder in VS Code with the PlatformIO
extension and use the build / upload buttons in the status bar.

## Usage

1. Configure your Wi-Fi credentials in the `wifi` module, then build and flash.
2. Open the serial monitor (115200). The ESP32 prints the URL of its web page.
3. In the browser:
   - click **Enter Config** to switch the radar into configuration mode
   - tune the distance / delay / threshold values, or set the three
     auto-generation coefficients
   - click **Auto Generate** and follow the on-screen guidance (e.g. leave the
     scene undisturbed so the radar can learn the background)
   - click **Write Param** to store the result, then **Exit Config**

## Notes

- While in configuration mode the radar stops reporting presence events; the
  UART log viewer still streams every byte for debugging the command exchange.
- The web page polls `/refresh` once per second; the log buffer is drained on
  read, so old lines scroll away naturally instead of repeating.
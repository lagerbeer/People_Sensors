# ESP32-C3 People Sensor (HLK-LD2410C)

A presence sensor built from an **HLK-LD2410C 24 GHz radar** and an **ESP32-C3**. A motion (PIR) sensor only sees movement. This radar also notices people who are sitting or standing still. The device has a live web dashboard, a calibration wizard, automatic **Home Assistant** setup over MQTT, and an optional LED and entry chime.

![People Sensor dashboard: live presence, signal strength for each distance band, detection range and sensitivity for each band](docs/dashboard.png)

## Features

- **Live dashboard** at `http://people-sensor-xxxxxx.local/`, updated several times a second over a WebSocket:
  - presence (yes or no);
  - distance and signal strength of a moving person and of a still person;
  - signal strength for each distance band ("gate") in engineering mode;
  - a 24-hour occupancy chart in 30-minute blocks;
  - a list of recent presence changes with timestamps.
- **Sensor tuning from the browser:**
  - detection range: the farthest gate for moving and for still people;
  - the no-one-detected timeout;
  - sensitivity thresholds for each gate.
- **Calibration wizard:** first records an empty room, then has you stand in each distance band. It then suggests a sensitivity threshold for each gate.
- **Home Assistant over MQTT:** entities appear automatically. See [Home Assistant](#home-assistant).
- **Feedback:** an LED stays on while someone is present. An optional buzzer beeps once when someone arrives. You can mute it from the dashboard or Home Assistant.
- **Wi-Fi setup portal** on first boot, so no Wi-Fi details are stored in the code. You can also set a static IP from the dashboard.
- **Firmware updates over Wi-Fi** from the dashboard. The board has two firmware slots, so a failed update doesn't leave it unusable.
- **Optional dashboard login.** If you forget it, hold the **BOOT** button for 3 seconds while powering on or resetting. That clears the login and keeps your Wi-Fi settings.
- **Self-recovery:** the device restarts if Wi-Fi stays down for 3 minutes.
- **Unique names for each board:** the network name and setup Wi-Fi name end in part of the board's MAC address. Several sensors can run the same firmware without clashing.

## Hardware

| LD2410C pin | ESP32-C3 pin |
|---|---|
| TX | GPIO20 (RX) |
| RX | GPIO21 (TX) |
| VCC | 5V |
| GND | GND |

| Extra | ESP32-C3 pin | Notes |
|---|---|---|
| LED | GPIO3 | on while someone is present |
| Buzzer | GPIO4 | active buzzer by default. See `BUZZER_*` in `include/config.h` for a passive one. |
| BOOT button | GPIO9 | onboard button; hold it at power-up to reset the login |

The radar talks to the board at 256000 baud. The serial log uses the C3's built-in USB, which leaves the board's serial port free for the radar.

## First-time setup

1. Build and flash (see [Building](#building)).
2. Connect to the Wi-Fi network **`LD2410-Sensor-Setup-xxxxxx`** from a phone or laptop and choose your Wi-Fi. The setup portal closes after 3 minutes and the device restarts to try again.
3. Open `http://people-sensor-xxxxxx.local/`, or the IP address printed on the serial log.
4. Run the **Calibration Wizard**, or set the detection range and gate sensitivity yourself.

## Home Assistant

Turn on MQTT and enter your broker in the dashboard's **Home Assistant / MQTT** panel. The settings are kept on the device. The sensor then appears in Home Assistant by itself.

| Entity | Type |
|---|---|
| Presence | binary sensor (`occupancy`) |
| Moving Distance / Stationary Distance / Detection Distance | sensors (cm) |
| Moving Energy / Stationary Energy | sensors (%) |
| Wi-Fi Signal | diagnostic sensor |
| Engineering Mode, Entry Chime | switches |
| Restart Sensor, Restart Device, Factory Reset Sensor | buttons |

State is published to `peoplesensor/<id>/state` as JSON. Commands are read from `peoplesensor/<id>/cmd/...`.

## Building

This is a [PlatformIO](https://platformio.org/) project for `esp32-c3-devkitm-1` (Arduino framework, `min_spiffs` partitions so wireless updates work).

```sh
pio run -t upload        # flash over USB
pio device monitor       # serial log at 115200 baud
```

To update over Wi-Fi afterwards, upload `.pio/build/esp32-c3-devkitm-1/firmware.bin` in the dashboard's **Firmware Update** panel.

Pins, update rates, the setup Wi-Fi name, buzzer type and the restart timeout are all in `include/config.h`.

## Files

| File | Contents |
|---|---|
| `src/main.cpp` | setup, Wi-Fi and network names, web server and WebSocket, firmware updates, radar reading, command handling |
| `src/webpage.h` | the dashboard (HTML, CSS, JS) |
| `src/mqtt_client.cpp` | MQTT connection, Home Assistant discovery, commands from Home Assistant |
| `src/settings.cpp` | MQTT, buzzer, login and network settings saved on the device |
| `src/occupancy.cpp`, `src/history.cpp` | 24-hour occupancy chart and recent-activity list |
| `src/feedback.cpp` | LED and entry chime |
| `include/commands.h` | command queue: changes from the web page or MQTT are applied in the main loop, which is the only code that talks to the radar |
| `include/config.h` | pins and settings you can change at build time |

## License

[MIT](LICENSE) © 2026 lagerbeer

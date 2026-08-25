#pragma once

// ---- LD2410C UART wiring ----
// Sensor TX -> ESP32-C3 GPIO20 (RX0)
// Sensor RX -> ESP32-C3 GPIO21 (TX0)   (needed to send config/maintenance commands)
// Sensor VCC -> 5V, Sensor GND -> GND
#define LD2410_RX_PIN 20
#define LD2410_TX_PIN 21
#define LD2410_BAUD 256000

// Prints every raw byte/frame the ld2410 library sees (or doesn't see) to
// the USB serial console. Handy for diagnosing a dead sensor UART link;
// noisy in normal use, so leave it at 0 unless actively debugging.
#define LD2410_DEBUG_LOGGING 0

// ---- WiFi setup portal (WiFiManager) ----
// On first boot / if saved WiFi fails, the device opens this AP so you can
// pick your WiFi network from a phone or laptop, no hardcoded credentials.
#define WIFI_PORTAL_SSID "LD2410-Sensor-Setup"
#define WIFI_PORTAL_TIMEOUT_S 180

// ---- Network identity ----
#define MDNS_HOSTNAME "people-sensor" // reachable at http://people-sensor.local

// ---- Web dashboard update rates ----
#define WS_STATE_INTERVAL_MS 150  // live target/gate data
#define WS_INFO_INTERVAL_MS 2000  // device/wifi info (heap, rssi, uptime)

// ---- Firmware version (shown in dashboard + MQTT device info) ----
#define FW_VERSION "1.1.0"

// ---- LED / buzzer feedback ----
// LED: on solid while presence is detected, off when clear.
// Buzzer: short beep on the CLEAR->PRESENT transition (an "entry chime"),
// muteable from the dashboard.
#define LED_PIN 3
#define BUZZER_PIN 4
#define BUZZER_ACTIVE_HIGH true  // flip to false if wired to sink instead of source current
#define BUZZER_IS_PASSIVE false  // false = simple on/off buzzer (most common); true = passive buzzer driven with tone()
#define BUZZER_TONE_HZ 2000      // only used when BUZZER_IS_PASSIVE is true
#define BUZZER_BEEP_MS 120

// ---- Presence event history (kept in RAM, resets on reboot) ----
#define HISTORY_SIZE 40

// ---- NTP (for real timestamps on history events / MQTT) ----
#define NTP_SERVER1 "pool.ntp.org"
#define NTP_SERVER2 "time.nist.gov"

// ---- MQTT / Home Assistant discovery ----
// Broker host/port/user/password are set from the dashboard's Integrations
// panel (stored in NVS flash), not hardcoded here.
#define MQTT_DISCOVERY_PREFIX "homeassistant"
#define MQTT_BASE_TOPIC "peoplesensor"
#define MQTT_RECONNECT_INTERVAL_MS 5000

// ---- Dashboard login (off by default; opt in from the Security panel) ----
// Recovery if you get locked out: hold the board's BOOT button for 3s while
// powering on / resetting it. This clears the saved login (WiFi is kept).
#define BOOT_BUTTON_PIN 9
#define AUTH_RESET_HOLD_MS 3000

// ---- Network robustness ----
// If WiFi stays disconnected this long, reboot to force a clean reconnect
// (useful for a device mounted somewhere hard to reach).
#define WIFI_WATCHDOG_TIMEOUT_MS (3UL * 60UL * 1000UL)

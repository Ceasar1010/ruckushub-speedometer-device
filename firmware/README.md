# Firmware

Arduino code for the device. Built with the Arduino IDE and Espressif's ESP32 board
package (see NOTES.md, "Firmware plan", for board settings and pins).

| Folder | What it does |
| --- | --- |
| `01_gps_battery_test/` | Hardware test: finds the GPS, shows fix, satellites, speed, elevation and battery voltage in the Serial Monitor. No screen yet. |

Board settings (Tools menu): ESP32S3 Dev Module · USB CDC On Boot: Enabled ·
Flash Size: 16MB · PSRAM: OPI PSRAM · Partition Scheme: 16M Flash (3MB APP/9.9MB FATFS).

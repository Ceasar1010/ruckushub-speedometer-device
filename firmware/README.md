# Firmware

Arduino code for the device. Built with the Arduino IDE and Espressif's ESP32 board
package (see NOTES.md, "Firmware plan", for board settings and pins).

| Folder | What it does |
| --- | --- |
| `01_gps_battery_test/` | Hardware test: finds the GPS, shows fix, satellites, speed, elevation and battery voltage in the Serial Monitor. No screen yet. Passed 29 Nov 2026. |
| `02_screen_test/` | The gauge on the real screen from live GPS (Black theme): arc, speed, satellites, battery, trip max, elevation. Uses Waveshare's screen driver. Needs ESP32 package 3.3.12 and the libraries "GFX Library for Arduino" and "U8g2". Works (29 Nov 2026). |
| `03_settings/` | Adds touch and the settings screen (hold 2 s while stopped, swipe, tap, hold buttons), all themes, brightness, settings saved in flash, power off from settings (BOOT or USB turns it on), battery low / empty. Same libraries as test 2. |
| `04_ui/` | Test 3 with the look and speed improved: smooth Barlow Condensed text (`aa_fonts.h`, made by `tools/make_aa_fonts.py`), smooth dial arcs, the picture sent from the second core while the next is drawn. Needs only "GFX Library for Arduino" (U8g2 no longer used). Preview: `04_ui/preview-gauge.png`. **Current firmware** (works, 29 Nov 2026). |
| `05_ui/` | Test 4 plus: smooth ticks, dots and rings; glow on the arc in the amber/red zones (pulsing in red); Auto brightness from the GPS time of day; start-up dial sweep; Layout setting (Dial / Digits). Same library as test 4. Preview: `05_ui/preview-dial-and-digits.png`. |

Board settings (Tools menu): ESP32S3 Dev Module · USB CDC On Boot: Enabled ·
Flash Size: 16MB · PSRAM: OPI PSRAM · Partition Scheme: 16M Flash (3MB APP/9.9MB FATFS).

# RuckusHub Speedometer device

A round-screen GPS speedometer for motorcycles and scooters, built on the Waveshare
ESP32-S3-Touch-AMOLED-1.43 with a Beitian BE-880 GPS. Rides sync to the Speedometer
phone app and from there to [RuckusHub](https://ruckushub.me).

- **Build guide (PDF):** [docs/RuckusHub-Speedometer-Build-Guide-v1.1.0-pre.1.pdf](docs/RuckusHub-Speedometer-Build-Guide-v1.1.0-pre.1.pdf) (official v1.0.0 guide: on the `main` branch)
- **Update your speedometer over USB-C (Chrome or Edge):** https://ceasar1010.github.io/ruckushub-speedometer-device/
- **Firmware:** [firmware/speedometer/](firmware/speedometer/) · [changelog](CHANGELOG.md) · [branches and releases](RELEASES.md)
- **Project notes and decisions:** [NOTES.md](NOTES.md)
- **Interface design:** open [simulator.html](simulator.html) in a browser
- **Case (round puck, version 2, not ready to print):** [case/case.scad](case/case.scad) · [parts list](case/PARTS.md)

![Case, front](case/preview-front.png)

On Wi-Fi, each speedometer shows in your router's device list as **RuckusHub-Speedo-XXXX**
(XXXX = the last 4 characters of its MAC address, also shown on its GPS & device page).


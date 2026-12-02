# PerfectPark

ESP32-S3 garage parking monitor with multiple HC-SR04 ultrasonic sensors, a
self-hosted web dashboard, and a JSON status API.

**Teach-with-AI guide (Windows + Mac):** [perfectpark.wildideazone.com](https://perfectpark.wildideazone.com/)  
**Hub page:** [wildideazone.com/projects/perfectpark](https://www.wildideazone.com/projects/perfectpark)  
**Part of:** [Wild Idea Zone](https://www.wildideazone.com/)

The guide uses **Grok Build** (the AI coding app formerly named **Cursor**).

## Features

- Multiple parking spots (default: 3, configurable)
- Vehicle detection up to ~7 ft (~213 cm)
- Target parked distance ~3 ft (~91 cm)
- Shows first-boot WiFi setup instructions on the built-in display
- Joins home WiFi with a captive-portal setup flow
- Serves a mobile-friendly dashboard from the ESP32-S3
- Exposes live status at `GET /api/status`
- Updates firmware and dashboard assets over local WiFi
- Static AI teaching guide for rebuilding and extending the project

## Getting started

Replace `<os>` with `mac` or `windows`. Plug the board in over USB, then:

1. Install tooling:

```bash
make on-<os>-install
```

2. Build firmware and sync the dashboard assets:

```bash
make on-<os>-build
```

3. Flash LittleFS + firmware to the board:

```bash
make on-<os>-deploy
```

4. On your phone, open WiFi settings and join **PerfectPark-Setup**.
5. Enter your home WiFi credentials in the captive portal and save. If the
   portal does not open automatically, visit `http://192.168.4.1/`.
6. Press the **reset** button on the device so the web server can start.
7. Open the dashboard at [http://perfectpark.local](http://perfectpark.local).

If mDNS does not resolve, use the IP shown on the display or in the serial
monitor (`make on-<os>-serial`).

### Windows notes

- Install [Git for Windows](https://git-scm.com/download/win) and a `make`
  tool (for example `choco install make`).
- `make on-windows-install` runs
  [`scripts/on-windows-install.ps1`](scripts/on-windows-install.ps1) to ensure
  Python 3.8+ and PlatformIO.
- Open a **new** terminal after install so `pio` is on PATH.
- Pass the USB serial port explicitly, for example:

```bash
make on-windows-deploy UPLOAD_PORT=COM3
make on-windows-serial UPLOAD_PORT=COM3
```

### Mac notes

- `make on-mac-install` installs PlatformIO with pip (Homebrew fallback).
- If `pio` is missing, add your Python user bin folder to PATH (often
  `~/Library/Python/3.x/bin`) and open a new terminal.
- Pass the USB serial device explicitly, for example:

```bash
make on-mac-deploy UPLOAD_PORT=/dev/cu.usbmodem101
make on-mac-serial UPLOAD_PORT=/dev/cu.usbmodem101
```

### Preview the dashboard without hardware

```bash
# Windows
python scripts/mock-status-server.py

# Mac
python3 scripts/mock-status-server.py
```

Then open [http://127.0.0.1:8080/](http://127.0.0.1:8080/).

### Preview the teaching guide locally

```bash
python3 -m http.server 8080 --directory guide
```

Open [http://127.0.0.1:8080/](http://127.0.0.1:8080/).

## Hardware

See the full **[wiring diagram](docs/wiring.md)** for pin connections, voltage
dividers, breadboard layout, and mounting guidance.

See the **[parts shopping list](docs/shopping-list.md)** for quantities, buying
notes, estimated cost, and specific links for **Amazon**, **Adafruit**, and
**Micro Center (Westmont, IL)**.

| Part | Qty | Notes |
|------|-----|-------|
| Waveshare ESP32-S3-Touch-LCD-1.47 | 1 | 172×320 built-in touch display |
| HC-SR04 ultrasonic sensor | 1 per spot | 5 V module |
| 1 kΩ + 2 kΩ resistors | 1 set per spot | Voltage divider on each Echo pin |
| 5 V USB power | 1 | Stable supply for ESP + sensors |

### Default GPIO map

| Spot | Trigger | Echo |
|------|---------|------|
| 1 | GPIO 4 | GPIO 5 |
| 2 | GPIO 6 | GPIO 7 |
| 3 | GPIO 15 | GPIO 16 |

**Important:** HC-SR04 Echo is 5 V. Use a divider before connecting Echo to ESP32 GPIO.

## Distance logic

| Distance | State | Meaning |
|----------|-------|---------|
| > 7 ft | `empty` | No vehicle in range |
| 3.5–7 ft | `approaching` | Vehicle detected |
| 2.5–3.5 ft | `parked` | In target zone |
| < 2.5 ft | `too_close` | Back up slightly |

## Project layout

```
PerfectPark/
├── guide/              # AI teaching site (GitHub Pages)
├── docs/
│   ├── wiring.md
│   └── shopping-list.md
├── firmware-arduino/   # v1 firmware (PlatformIO + Arduino)
├── firmware-esp-idf/   # future ESP-IDF port
├── web/                # ESP dashboard source files
└── scripts/
    ├── sync-web.sh
    ├── mock-status-server.py
    └── on-windows-install.ps1
```

## OTA updates

OTA is available after the first USB deployment. The default hostname is
`perfectpark.local`; use the device IP if mDNS is unavailable.

To update both the LittleFS dashboard and firmware from PlatformIO:

```bash
make on-esp32-ota ESP32_HOST=perfectpark.local
```

For the 2-spot environment:

```bash
make on-esp32-ota ESP32_ENV=esp32-s3-devkitc-1-2spots
```

The target uploads LittleFS first, waits for the ESP32 to restart, and then
uploads firmware. Override `OTA_REBOOT_WAIT` if the device takes longer than
eight seconds to reconnect.

You can also upload images from the **OTA Updates** panel in the dashboard.
Build the selected environment and its filesystem image first:

```bash
cd firmware-arduino
pio run -e esp32-s3-devkitc-1
pio run -e esp32-s3-devkitc-1 -t buildfs
```

Then select:

- `.pio/build/esp32-s3-devkitc-1/firmware.bin` for firmware
- `.pio/build/esp32-s3-devkitc-1/littlefs.bin` for dashboard assets

OTA has no password and is intended only for a trusted private LAN. Anyone who
can reach the device can replace its software. If an update fails or the device
does not boot, reconnect it over USB and run the normal deploy target:

```bash
make on-esp32-deploy UPLOAD_PORT=/dev/cu.usbmodem...   # Mac
make on-esp32-deploy UPLOAD_PORT=COM3                  # Windows
```

## API example

`GET /api/status`

```json
{
  "device": "PerfectPark",
  "version": "1.0.0",
  "spot_count": 3,
  "detect_ft": 7.0,
  "park_target_ft": 3.0,
  "spots": [
    {
      "id": 1,
      "label": "Spot 1",
      "state": "parked",
      "occupied": true,
      "valid": true,
      "distance_cm": 94.2,
      "distance_ft": 3.1,
      "updated_at": 123456
    }
  ]
}
```

## Configuration

Edit `firmware-arduino/include/config.h` or use PlatformIO environments:

- Default 3 spots: `esp32-s3-devkitc-1`
- 2 spots: `esp32-s3-devkitc-1-2spots`

## Hosting the teaching guide

The guide in `guide/` deploys to GitHub Pages on pushes to `main`
(`.github/workflows/deploy.yml`). Custom domain:
`perfectpark.wildideazone.com`.

DNS (Cloudflare zone `wildideazone.com`, DNS only / grey cloud):

```text
CNAME perfectpark → dwisnowski.github.io
```

After the first successful Pages deploy, turn on **Enforce HTTPS** in the
repo Pages settings once the certificate is ready.

## Development notes

- Edit UI files in `web/`, then run `./scripts/sync-web.sh` before `uploadfs`.
- Do not put teaching-guide files under `web/`; they are not flashed to the ESP.
- Arduino firmware is the v1 target. ESP-IDF will follow the same API and UI.
- PlatformIO is pinned to `espressif32@9.0.0` with GFX Library `1.7.0` for
  Arduino-ESP32 4.x compatibility.

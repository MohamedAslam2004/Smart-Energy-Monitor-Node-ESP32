# Smart Energy Monitor Node - ESP32

<div align="center">

<img src="./assets/smart-energy-monitor-setup.png" width="78%" alt="Smart Energy Monitor hardware setup with LCD, ESP32, current sensor and mobile dashboard"/>

<br/>

<img src="./assets/smart-energy-monitor-banner.gif" width="100%" alt="Animated Smart Energy Monitor banner with an energy signal and project hardware"/>

<br/>

<img src="https://img.shields.io/badge/MCU-ESP32-E7352C?style=for-the-badge&logo=espressif&logoColor=white" alt="ESP32"/>
<img src="https://img.shields.io/badge/Framework-ESP--IDF-1282A2?style=for-the-badge&logo=espressif&logoColor=white" alt="ESP-IDF"/>
<img src="https://img.shields.io/badge/RTOS-FreeRTOS-009639?style=for-the-badge" alt="FreeRTOS"/>
<img src="https://img.shields.io/badge/Cloud-Firebase-DD2C00?style=for-the-badge&logo=firebase&logoColor=white" alt="Firebase"/>

<img src="https://img.shields.io/badge/Voltage-ZMPT101B-1F6FEB?style=flat-square" alt="ZMPT101B"/>
<img src="https://img.shields.io/badge/Current-ACS712-8957E5?style=flat-square" alt="ACS712"/>
<img src="https://img.shields.io/badge/Display-LCD2004-0A66C2?style=flat-square" alt="LCD2004"/>
<img src="https://img.shields.io/badge/Status-Working%20Firmware-2EA043?style=flat-square" alt="Working firmware"/>

<br/>

[Overview](#overview) · [Features](#features) · [Gallery](#gallery) · [Architecture](#architecture) · [Hardware](#hardware) · [Getting Started](#getting-started) · [Firebase](#firebase-configuration) · [Project Structure](#project-structure) · [Author](#author)

</div>

> [!WARNING]
> This project measures mains voltage. Work on AC wiring only if you are qualified, use an appropriately isolated voltage sensor and fused enclosure, and never connect an AC source directly to the ESP32 ADC. Firmware and sensor calibration should be validated against calibrated instruments before relying on protection limits.

<a id="overview"></a>

## Overview

**Smart Energy Monitor Node** is an ESP32-based embedded energy monitoring system for measuring mains electrical parameters and reporting them locally and remotely.

The firmware synchronously samples a ZMPT101B voltage sensor and an ACS712 current sensor, analyzes a 400 ms measurement window with harmonic DFT processing, and publishes readings to:

- a 20x4 I2C LCD,
- an on-device ESP-IDF application log, and
- Firebase Realtime Database through authenticated REST requests.

<a id="features"></a>

## Features

| Feature | Implementation |
|---------|----------------|
| Voltage measurement | ZMPT101B on GPIO34 / ADC1_CH6 |
| Current measurement | ACS712 on GPIO35 / ADC1_CH7 |
| 50 Hz mains estimation | Zero-crossing period estimation |
| Harmonic analysis | Single-bin DFT for the fundamental and up to six harmonics |
| Real power | Harmonic voltage-current power calculation |
| Apparent power | `Vrms × Irms` |
| Power factor | `Real power / Apparent power` |
| Energy accounting | Accumulated kWh with NVS persistence |
| Load detection | Hysteresis: 0.30 A ON / 0.15 A OFF |
| Overcurrent protection | Configurable trip threshold and confirmation count |
| Local display | 20x4 PCF8574 LCD, I2C addresses 0x27 or 0x3F |
| Cloud telemetry | Firebase authentication and live JSON upload |
| Connectivity | Wi-Fi station mode with automatic reconnect |
| Tasking | FreeRTOS tasks for authentication and cloud publishing |

<a id="gallery"></a>

## Gallery

<table>
<tr>
<td align="center" width="50%">
  <img src="Hardware%20and%20Design/Hardware%20Images/Final%20Assembly.jpg" alt="Final assembly"/>
  <br/><sub><b>Final assembly</b></sub>
</td>
<td align="center" width="50%">
  <img src="Hardware%20and%20Design/Hardware%20Images/Internal%20Components.jpg" alt="Internal components"/>
  <br/><sub><b>Internal components</b></sub>
</td>
</tr>
<tr>
<td align="center" width="50%">
  <img src="Hardware%20and%20Design/dashboard/Dashboard-Web.png" alt="Web dashboard"/>
  <br/><sub><b>Dashboard interface</b></sub>
</td>
<td align="center" width="50%">
  <img src="Hardware%20and%20Design/dashboard/Energy%20Cost%20Estimation.png" alt="Energy cost estimation"/>
  <br/><sub><b>Energy cost estimation</b></sub>
</td>
</tr>
</table>

<a id="architecture"></a>

## System Architecture

```mermaid
flowchart LR
    MAINS["230 V AC<br/>Mains supply"] --> ZMPT["ZMPT101B<br/>Voltage isolation"]
    MAINS --> ACS["ACS712-30A<br/>Current sensing"]
    ZMPT -- "GPIO34<br/>ADC1_CH6" --> ESP["ESP32<br/>ESP-IDF"]
    ACS -- "GPIO35<br/>ADC1_CH7" --> ESP

    ESP --> LCD["LCD2004<br/>I2C 0x27 / 0x3F"]
    ESP --> NVS["ESP32 NVS<br/>Persistent kWh"]
    ESP --> WIFI["Wi-Fi<br/>Station mode"]
    WIFI --> AUTH["Firebase<br/>Authentication"]
    AUTH --> DB["Realtime Database<br/>/energy_monitor/live"]
    DB --> DASH["Web Dashboard<br/>Desktop / mobile"]

    ESP --> RELAY["Relay / GPIO26<br/>Protection output"]

    style MAINS fill:#da3633,color:#fff,stroke:#da3633
    style ESP fill:#E7352C,color:#fff,stroke:#E7352C
    style DB fill:#F5821F,color:#fff,stroke:#F5821F
    style DASH fill:#2ea043,color:#fff,stroke:#2ea043
```

<p align="center">
  <img src="Hardware%20and%20Design/System-Block%20Diagram.jpg" width="92%" alt="System block diagram"/>
</p>

## Firmware Processing

The measurement loop:

1. Samples voltage and current synchronously at 250 microseconds.
2. Collects 1,600 samples per window, approximately 400 ms.
3. Estimates mains frequency from voltage zero crossings.
4. Uses a harmonic DFT to reject broadband ADC and supply noise.
5. Calculates harmonic RMS voltage and current.
6. Computes real power, apparent power, power factor and frequency.
7. Updates the LCD and Firebase queue.
8. Stores accumulated energy in NVS every five minutes or when the load turns off.

| Parameter | Firmware value |
|-----------|----------------|
| ADC unit | ADC1 |
| Voltage channel | GPIO34 / ADC1_CH6 |
| Current channel | GPIO35 / ADC1_CH7 |
| Sample interval | 250 µs |
| Window size | 1,600 samples |
| Analysis range | 45-55 Hz |
| Harmonics | 7 |
| Load ON threshold | 0.30 A |
| Load OFF threshold | 0.15 A |
| Overcurrent limit | 5.0 A |
| Confirmation count | 3 |
| Energy save interval | 5 minutes |

<a id="hardware"></a>

## Hardware

### Bill of Materials

| Component | Purpose |
|-----------|---------|
| ESP32 development board | Main controller, ADC, Wi-Fi and FreeRTOS |
| ZMPT101B module | Isolated AC voltage sensing |
| ACS712-30A module | AC/DC current sensing |
| 20x4 LCD with PCF8574 backpack | Local live readings |
| Relay module | Protection/control output |
| 10 kΩ top / 22 kΩ bottom divider | ADC signal attenuation |
| 0.1 µF capacitor | ADC input filtering |
| Breadboard / PCB enclosure | Mechanical assembly |

### Pin Map

| Function | GPIO | ESP32 ADC / Interface |
|----------|:----:|-----------------------|
| Voltage input | 34 | ADC1_CH6 |
| Current input | 35 | ADC1_CH7 |
| LCD SDA | 21 | I2C |
| LCD SCL | 22 | I2C |
| Relay output | 26 | GPIO output, active-low |

### LCD Data

The display renders voltage, current, real power, power factor, accumulated energy and load status.

```
SMART ENERGY MONITOR
V: 230.0V I:  1.25A
P:  288W PF:0.98
E:  0.1250 kWh L:ON
```

> [!NOTE]
> The relay is initialized safely, but its live Firebase `relay_state` field is currently reported as `false`. Remote relay control is not implemented in the present firmware.

## Relay and Overcurrent Behavior

The firmware monitors RMS current and requires three consecutive readings above 5.0 A before tripping GPIO26 low.

When tripped:

- the relay is switched to its safe OFF level,
- an overcurrent event is recorded in the Firebase payload,
- the trip condition remains latched until reset, and
- the trip current and threshold are uploaded with live telemetry.

Both `OVERCURRENT_LIMIT_A` and `OVERCURRENT_CONFIRM_COUNT` can be adjusted in `Firmware/main/main.c`.

## Protection and Calibration

- Calibrate voltage and current sensors separately with a calibrated multimeter and clamp meter.
- Sensor calibration constants are in `Firmware/main/measurement.c`.
- Start with a resistive load when checking phase correction.
- Verify ADC headroom by checking V-pin and I-pin mean/range warnings in serial logs.
- Confirm the ACS712 zero-current output is approximately 2.5 V before scaling.
- Confirm ZMPT101B and divider output stay within the ESP32 ADC range.
- Keep mains and low-voltage domains physically isolated.

<a id="getting-started"></a>

## Getting Started

### Prerequisites

- ESP-IDF v5.x
- ESP32 development board
- USB data cable
- ZMPT101B, ACS712 and LCD2004
- A Wi-Fi network
- A Firebase project with Email/Password authentication

### 1. Clone the repository

```bash
git clone <your-repository-url>
cd <your-repository-folder>/Firmware
```

### 2. Create the private Firebase configuration

Create `Firmware/main/firebase_config.h`:

```c
#pragma once

#define WIFI_SSID      "YOUR_WIFI_SSID"
#define WIFI_PASSWORD  "YOUR_WIFI_PASSWORD"

#define FIREBASE_API_KEY       "YOUR_FIREBASE_WEB_API_KEY"
#define FIREBASE_DATABASE_URL  "https://YOUR_PROJECT.firebaseio.com"
#define FIREBASE_EMAIL         "YOUR_DEVICE_ACCOUNT_EMAIL"
#define FIREBASE_PASSWORD      "YOUR_DEVICE_ACCOUNT_PASSWORD"
```

This file is excluded by `.gitignore` and must not be committed.

<a id="firebase-configuration"></a>

## Firebase Configuration

1. Open Firebase Console and create or select a project.
2. Enable **Authentication → Sign-in method → Email/Password**.
3. Create a dedicated device account.
4. Create a Realtime Database.
5. Configure database rules so this account can read/write the `energy_monitor` path.
6. Copy the Web API key and database URL into `firebase_config.h`.

Live data is written to:

```text
/energy_monitor/live.json
```

The payload contains:

```json
{
  "voltage": 230.0,
  "current": 1.25,
  "real_power": 287.5,
  "apparent_power": 287.5,
  "power_factor": 1.0,
  "frequency": 50.0,
  "energy_kwh": 0.125,
  "load_on": true,
  "relay_state": false,
  "overcurrent_trip": false,
  "trip_current": 0.0,
  "overcurrent_limit": 5.0,
  "uptime_ms": 864000
}
```

Example database rules should be restricted to authenticated users and tested for your deployment:

```json
{
  "rules": {
    "energy_monitor": {
      ".read": "auth != null",
      ".write": "auth != null"
    }
  }
}
```

### 3. Set the target and flash

```bash
idf.py set-target esp32
idf.py build
idf.py -p COM5 flash monitor
```

Replace `COM5` with the serial port reported by your operating system.

## Expected Serial Output

```text
I (0) ENERGY: =================================================
I (0) ENERGY: ENERGY MONITOR STARTED
I (0) WIFI: Wi-Fi connected successfully!
I (0) FIREBASE_AUTH: Firebase authentication completed successfully!
I (0) FIREBASE_DB: Uploading live measurements...
I (0) FIREBASE_DB: Firebase upload successful (HTTP 200)
I (0) ENERGY: Load: ON | V: 230.0 V | I: 1.25 A
```

<a id="project-structure"></a>

## Project Structure

```text
Smart-Energy-Monitor-Node-ESP32/
├── Firmware/
│   ├── CMakeLists.txt
│   └── main/
│       ├── main.c                 # Application tasks and protection logic
│       ├── measurement.c/.h       # ADC sampling and harmonic DFT
│       ├── power_cal.c/.h         # Power and power-factor calculation
│       ├── energy_storage.c/.h    # NVS energy persistence
│       ├── lcd2004.c/.h           # 20x4 I2C display
│       ├── wifi_manager.c/.h      # Wi-Fi station connectivity
│       ├── firebase_auth.c/.h     # Firebase sign-in and token refresh
│       ├── firebase_db.c/.h       # Live database REST upload
│       └── firebase_config.h      # Private local configuration
│
└── Hardware and Design/
    ├── System-Block Diagram.jpg
    ├── Circuit Diagram.png
    ├── Schematics.webp
    ├── Hardware Images/
    └── dashboard/
```

## Development Notes

- ADC calibration uses ESP-IDF line-fitting calibration when available.
- Measurements are based on the fundamental and harmonics up to the seventh harmonic.
- The implementation uses FreeRTOS queues so publishing and measurement tasks remain decoupled.
- Firebase ID tokens are refreshed after HTTP 401 responses.
- Energy is persisted in NVS as milli-kWh (`mWh`) to avoid floating-point storage.

## Limitations

- Relay control is initialized but remote control is not implemented.
- Dashboard source files are not present in this repository; the repository includes dashboard screenshots/assets.
- Physical mains isolation and enclosure requirements must be completed for a final instrument.
- Sensor accuracy depends on mechanical alignment, calibration and ADC line fitting.
- Firebase credentials in `firebase_config.h` are local secrets and must never be committed.

## Troubleshooting

| Symptom | Check |
|---------|-------|
| Wi-Fi does not connect | SSID/password, 2.4 GHz support and router authentication mode |
| Firebase upload fails | Account credentials, API key, database URL and database rules |
| Current is always near zero | ACS712 orientation, ADC pin, divider and load range |
| Voltage is out of range | ZMPT101B trimpot, divider values and GPIO34 wiring |
| LCD is not detected | Address 0x27 or 0x3F, SDA/SCL wiring and PCF8574 power |
| Overcurrent trips unexpectedly | Calibration, measurement threshold and sensor zero-point |
| Energy resets after boot | NVS initialization or flash erase |

<a id="author"></a>

## Author

**Mohamed Aslam H**  
B.E. Electrical and Electronics Engineering  
Sri Krishna College of Technology, Coimbatore

[![Portfolio](https://img.shields.io/badge/Portfolio-090909?style=for-the-badge&logo=githubpages&logoColor=white)](https://mohamedaslam2004.github.io/Mohamed-Aslam-H-Portfolio/)
[![GitHub](https://img.shields.io/badge/GitHub-181717?style=for-the-badge&logo=github&logoColor=white)](https://github.com/MohamedAslam2004)
[![LinkedIn](https://img.shields.io/badge/LinkedIn-0A66C2?style=for-the-badge&logo=linkedin&logoColor=white)](https://www.linkedin.com/in/mdaslamh/)
[![Gmail](https://img.shields.io/badge/Gmail-EA4335?style=for-the-badge)](mailto:mohamed2004aslam@gmail.com)

## License

No license file is currently included. Add a repository license before reuse or redistribution.

<div align="center">

Built with ESP32, ESP-IDF and FreeRTOS · Designed for connected energy monitoring

⭐ If you find this project useful, consider giving it a star.

</div>

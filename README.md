# SmartOS

End-to-end **ESP32 CYD (2.4")** firmware + **native iPhone (Xcode)** companion.

| Piece | Path |
|-------|------|
| Firmware (PlatformIO) | `firmware/` |
| Firmware (Arduino IDE `.ino`) | `firmware/Arduino/SmartOS_CYD/` |
| iPhone app | `ios/SmartOS.xcodeproj` |

Hardware target: **ESP32-2432S028R** (“Cheap Yellow Display”), USB CH340 → `/dev/ttyUSB0` on Linux.

---

## What’s included

**On the CYD**
- iPhone-style touch UI (home grid, dock, status bar with BLE + Wi‑Fi + battery)
- Wi‑Fi join + NTP clock (CET/CEST)
- BLE GATT peripheral `SmartOS-CYD` for iOS CoreBluetooth
- Messages, Music mirror, Phone dial UI, Settings

**On iPhone**
- Connect over Bluetooth
- Provision Wi‑Fi over BLE
- Messages, remote control, brightness
- Music library (plays on iPhone / AirPods; CYD shows now-playing)
- Phone dial events synced to the CYD

---

## 1) Download this repo

### Option A — Git
```bash
git clone https://github.com/Chotk1y/SmartOS.git
cd SmartOS
```

### Option B — ZIP
1. Open https://github.com/Chotk1y/SmartOS  
2. Click **Code → Download ZIP**  
3. Unzip

---

## 2) Flash the CYD firmware

You only need **one** of the two methods below.

### Method A — PlatformIO (recommended)

**Install**
- [PlatformIO Core](https://platformio.org/install/cli) or the PlatformIO IDE extension in VS Code / Cursor

**Flash**
```bash
cd firmware
pio run -e cyd -t upload
```

**Serial monitor**
```bash
pio device monitor -e cyd
```

You should see:
```text
SmartOS CYD starting
SmartOS ready
```

**Board settings used**
- Board: `esp32dev`
- Partition: `huge_app`
- Upload port: set in `firmware/platformio.ini` (`upload_port = /dev/ttyUSB0`)  
  On Windows use `COM3` (or whatever Device Manager shows).  
  On macOS often `/dev/cu.usbserial-*`.

Change Wi‑Fi default SSID (optional) in `platformio.ini`:
```ini
'-DWIFI_SSID_DEFAULT="YourNetwork"'
'-DWIFI_PASS_DEFAULT=""'
```
Password can also be entered on the CYD keyboard or pushed from the iPhone app over BLE.

---

### Method B — Arduino IDE

1. Install [Arduino IDE 2](https://www.arduino.cc/en/software)
2. Install **esp32** board package (Boards Manager → “esp32 by Espressif”)
3. Install libraries:
   - **TFT_eSPI** (Bodmer)
   - **XPT2046_Touchscreen** (Paul Stoffregen)
4. Copy TFT setup:
   ```text
   firmware/Arduino/User_Setup_CYD.h
   →  Documents/Arduino/libraries/TFT_eSPI/User_Setup.h
   ```
   (replace the existing file)
5. Open:
   ```text
   firmware/Arduino/SmartOS_CYD/SmartOS_CYD.ino
   ```
6. Tools:
   - Board: **ESP32 Dev Module**
   - Partition Scheme: **Huge APP (3MB No OTA)**
   - Upload Speed: **921600**
   - Port: your CYD serial port
7. Click **Upload**

---

## 3) First boot on the CYD

1. Plug USB power (or keep the USB cable used for flashing).
2. Screen should show a short color flash, then **SmartOS**.
3. Open **Wi‑Fi** → pick network → type password → **Join**  
   *or* use the iPhone app (next section).
4. After Wi‑Fi connects, the clock syncs via NTP.

If the screen is black: try another USB cable/port. Firmware forces backlight on GPIO 21 (and 27).

If touch feels wrong: press firmly (resistive panel). Recalibration constants are at the top of `firmware/src/main.cpp`.

---

## 4) Build & run the iPhone app (Xcode)

**Requirements**
- Mac with **Xcode 15+**
- iPhone on **iOS 17+**
- Apple ID (free team is enough for personal device)

**Steps**
1. On your Mac, open:
   ```text
   ios/SmartOS.xcodeproj
   ```
2. Select the **SmartOS** target → **Signing & Capabilities**
3. Choose your **Team** (Personal Team is fine)
4. Change Bundle ID if needed (default `com.smartos.cyd`)
5. Plug in iPhone, trust the computer, enable Developer Mode if asked
6. Select your iPhone as the run destination → press **Run**
7. On first launch, allow **Bluetooth**

**In the app**
1. **Connect** → Scan → select **SmartOS-CYD**
2. **Wi‑Fi** → enter SSID/password → **Send to CYD over Bluetooth**
3. **Music** → import audio from Files → play (routes to AirPods if connected in Control Center)
4. **Messages** / **Phone** / **Control** for the rest

---

## 5) BLE protocol (for your own clients)

Advertising name: `SmartOS-CYD`

| Role | UUID |
|------|------|
| Service | `A1B20001-C0DE-4F00-9A11-534D4152544F` |
| RX (write) | `A1B20002-C0DE-4F00-9A11-534D4152544F` |
| TX (notify) | `A1B20003-C0DE-4F00-9A11-534D4152544F` |
| INFO (read) | `A1B20004-C0DE-4F00-9A11-534D4152544F` |

Examples phone → device:
```text
WIFI:MySSID|MyPassword
WIFI:SCAN
CMD:PLAY
CMD:NOWPLAYING:Song Title|Artist|1
CALL:123456789
hello from phone
```

More detail: `firmware/IOS_BLE.md` and `ios/SmartOS/Core/BLE/BLEProtocol.swift`.

---

## Repo layout

```text
SmartOS/
├── README.md                 ← you are here
├── firmware/
│   ├── platformio.ini
│   ├── src/main.cpp
│   ├── include/ble_protocol.h
│   ├── IOS_BLE.md
│   └── Arduino/
│       ├── User_Setup_CYD.h
│       └── SmartOS_CYD/SmartOS_CYD.ino
└── ios/
    ├── SmartOS.xcodeproj
    └── SmartOS/              ← SwiftUI app sources
```

---

## Troubleshooting

| Problem | Fix |
|---------|-----|
| `Permission denied` on serial | Linux: add user to `dialout`, replug USB |
| Upload fails / timeout | Hold **BOOT** on some boards while upload starts; lower upload speed to `460800` |
| Black screen | Power-cycle; confirm CYD 2.4" ILI9341; check USB power |
| App can’t find device | CYD powered + advertising; iPhone Bluetooth on; stay near device |
| Wi‑Fi joins then drops | Recheck password; 2.4 GHz only (ESP32 has no 5 GHz) |
| Music silent on AirPods | Connect AirPods in iOS Control Center first; app uses system audio route |

---

## License

Use freely for personal / educational projects.
# SpO2 & Heart Rate Monitor

A **real-time SpO2 (blood oxygen) and heart rate monitoring system** using the MAX30102 optical sensor with BLE (Bluetooth Low Energy) connectivity on the Adafruit QT Py ESP32-C3 microcontroller.

---

## Features

✓ **Real-time SpO2 measurement** — continuous blood oxygen saturation monitoring
✓ **Heart rate detection** — beat-by-beat pulse detection with BPM calculation
✓ **BLE wireless transmission** — stream data to mobile/desktop apps
✓ **Multi-device support** — 3 independent armbands with unique device IDs
✓ **Low power** — optimized for battery-powered wearable operation
✓ **Compact form factor** — Adafruit QT Py ESP32-C3 (ultra-compact)
✓ **I2C communication** — flexible pin configuration

---

## Hardware Requirements

| Component | Description | Quantity |
|-----------|-------------|----------|
| **Adafruit QT Py ESP32-C3** | 32-bit microcontroller with BLE | 1 |
| **MAX30102** | Optical pulse oximetry sensor | 1 |
| **USB-C cable** | Power and programming | 1 |
| **Micro LiPo battery** | (Optional) for portable use | 1 |

### Wiring Diagram

```
MAX30102 (I2C)  →  Adafruit QT Py ESP32-C3
─────────────────────────────────────────────
GND             →  GND
VCC (3.3V)      →  3.3V
SCL             →  GPIO 5
SDA             →  GPIO 4
INT (optional)  →  (not used in this sketch)
```

---

## Pin Configuration

| GPIO | Signal | Function |
|------|--------|----------|
| GPIO 4 | I2C_SDA | MAX30102 data line |
| GPIO 5 | I2C_SCL | MAX30102 clock line |
| USB-C | Power | 5V input or battery |

> **Note:** Pins 4 & 5 can be modified in `src/main.cpp` under `I2C_SDA` and `I2C_SCL` defines.

---

## Libraries

- **[SparkFun MAX3010x Pulse and Proximity Sensor Library](https://github.com/sparkfun/SparkFun_MAX3010x_Sensor_Library)** (v1.1.2)
  Handles MAX30102 sensor communication and raw data acquisition.

- **[BLEDevice/BLEServer/BLEUtils](https://github.com/espressif/arduino-esp32)** (ESP32 core)
  Native BLE support for wireless data transmission.

---

## Installation & Build

### Prerequisites
- **PlatformIO** (VS Code extension or CLI)
- **Arduino IDE** (alternative)

### Option 1: PlatformIO (Recommended)

1. Clone or open this project:
   ```bash
   cd SpO2_HR_Monitor
   ```

2. Install dependencies:
   ```bash
   pio pkg install
   ```

3. Build:
   ```bash
   pio run -e adafruit_qtpy_esp32c3
   ```

4. Upload:
   ```bash
   pio run -e adafruit_qtpy_esp32c3 -t upload
   ```

5. Monitor serial output:
   ```bash
   pio device monitor -b 115200
   ```

### Option 2: Arduino IDE

1. Open `src/main.cpp` in Arduino IDE
2. Install libraries via **Sketch → Include Library → Manage Libraries**:
   - Search for `MAX3010x` and install **SparkFun MAX3010x**
3. Select board: **Tools → Board → esp32 → Adafruit QT Py ESP32-C3**
4. Select port and upload

---

## Usage

### Startup

1. **Power on** the device (USB or battery)
2. **Serial output** appears at `115200 baud`:
   ```
   MAX30102 initialized!
   BLE Server started.
   Device ID: 1
   MAC address: XX:XX:XX:XX:XX:XX
   ```

3. **Pair with a BLE app** (e.g., "Serial Bluetooth Terminal", "nRF Connect")
   - Service UUID: `3b2c1e00-8c9e-4d9d-8c0b-5e9b2bbd0001`
   - Device ID Char: `3b2c1e02-8c9e-4d9d-8c0b-5e9b2bbd0001`
   - Data Char: `3b2c1e01-8c9e-4d9d-8c0b-5e9b2bbd0001`

### Sensor Placement

1. **Position** MAX30102 on inner wrist or top of finger
2. **Keep still** — stable contact improves accuracy
3. **Good light seal** — minimize external light interference
4. **Wait ~10 seconds** for finger detection and SpO2 calculation

### Serial Monitor Output

```
HR: 72 BPM | SpO2: 96%
HR: 71 BPM | SpO2: 97%
HR: 73 BPM | SpO2: 96%
```

---

## Configuration

Edit `src/main.cpp` to customize:

```cpp
#define I2C_SDA 4              // I2C data pin
#define I2C_SCL 5              // I2C clock pin
#define SAMPLE_RATE_HZ 100     // 50 or 100 recommended
#define BUFFER_SIZE 200        // samples (2 seconds @ 100Hz)
#define BLE_NOTIFY_MS 300      // update frequency (ms)
#define device_id 1            // 1, 2, or 3 for multiple armbands
```

---

## Data Transmission (BLE)

### Custom Notification Format

The device sends a **UTF-8 JSON string** every 300 ms to the Data Characteristic:

```json
{
  "device": 1,
  "hr": 72,
  "spo2": 96,
  "quality": 85
}
```

| Field | Type | Range | Description |
|-------|------|-------|-------------|
| `device` | int | 1–3 | Device ID (armband identifier) |
| `hr` | int | 30–200 | Heart rate in beats per minute |
| `spo2` | int | 0–100 | Oxygen saturation percentage |
| `quality` | int | 0–100 | Signal quality / confidence |

---

## SpO2 Algorithm

The SpO2 (pulse oximetry) is calculated using:

1. **IR + RED LED signals** captured at 100 Hz
2. **Peak detection** — identifies systolic and diastolic waveform peaks
3. **AC/DC ratio** — compares alternating current (pulse) to DC (baseline)
4. **Empirical formula** — converts ratio to SpO2 percentage
5. **Averaging** — smooths rapid fluctuations for stable reading

> **Accuracy:** ±2–3% typical (factory calibration varies)

---

## Troubleshooting

| Symptom | Possible Cause | Solution |
|---------|-------------|----------|
| No sensor detection | I2C wiring error | Check GPIO 4/5 connections; verify pullups (~10kΩ) |
| SpO2 stuck at 0% | Poor finger contact | Increase pressure; ensure skin-sensor contact |
| HR = 0, no beats | Sensor too far from finger | Move closer and apply firm pressure |
| BLE not visible | BLE not enabled | Restart device; check Bluetooth power on host |
| Serial garbage | Wrong baud rate | Set to **115200** in Serial Monitor |

---

## Advanced

### Using Multiple Armbands

Each device can have a unique `device_id` (1, 2, or 3). Change in `src/main.cpp`:
```cpp
uint8_t device_id = 2;  // Device 2
```

All three armbands broadcast on the same BLE service, distinguished by `device` field in JSON.

### Low Power Mode

For battery operation:
- Reduce `SAMPLE_RATE_HZ` to 50
- Increase `BLE_NOTIFY_MS` to 500 ms
- Use a sleep timer during idle periods

### Custom BLE UUIDs

Modify in `src/main.cpp`:
```cpp
static const char *SERVICE_UUID = "your-uuid-here";
```

---

## References

- [MAX30102 Datasheet](https://datasheets.maximintegrated.com/en/ds/MAX30102.pdf)
- [Adafruit QT Py ESP32-C3 Pinout](https://learn.adafruit.com/adafruit-qt-py-esp32-c3)
- [SparkFun MAX3010x Library](https://github.com/sparkfun/SparkFun_MAX3010x_Sensor_Library)
- [ESP32 BLE Arduino](https://github.com/espressif/arduino-esp32/tree/master/libraries/BLE)

---

## License

MIT License — see [LICENSE](LICENSE) file for details.

**Copyright © 2026 Hossam Mamdouh**

---

## Support & Contributions

For issues, questions, or contributions:
- Open an issue on GitHub
- Check wiring and sensor placement first
- Provide serial output and error messages

---

## Disclaimer

⚠️ **Medical Device Notice**
This device is for **educational and hobby purposes only**. It is **not** certified for medical diagnosis or treatment. Do not rely on this device for clinical decisions. Always consult a healthcare professional for accurate SpO2 and heart rate assessment.

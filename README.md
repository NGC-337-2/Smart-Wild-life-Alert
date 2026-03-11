# Smart Wildlife Intrusion Alert System

A dual-layer detection system for protecting agricultural land from wildlife intrusions. Built on the ESP32 platform with IoT connectivity via Blynk and Telegram notifications.

![Platform](https://img.shields.io/badge/Platform-ESP32%20DevKit%20v1-blue)
![License](https://img.shields.io/badge/License-MIT-green)
![Status](https://img.shields.io/badge/Status-Active-brightgreen)

---

## 📋 Overview

This project implements a **smart wildlife intrusion detection system** designed for farms and agricultural areas. It uses a **two-layer detection approach** to minimize false alarms:

1. **Layer 1**: PIR motion sensor detects movement
2. **Layer 2**: IR obstacle sensor confirms presence of a solid object

When both sensors are triggered, the system activates multiple deterrent mechanisms and sends instant notifications to the farmer via Blynk app and Telegram.

---

## 🛠 Hardware Requirements

| Component | Quantity | Notes |
|-----------|----------|-------|
| ESP32 DevKit v1 | 1 | Main controller |
| PIR Motion Sensor (HC-SR501) | 1 | Layer-1 detection |
| IR Obstacle Sensor (FC-51) | 1 | Layer-2 confirmation |
| Servo Motor (SG90) | 1 | Scare mechanism |
| Active Buzzer | 1 | Audio alarm |
| LED (any color) | 1 | Visual indicator |
| Jumper Wires | As needed | Connections |

---

## 📚 Dependencies

Install the following libraries via PlatformIO Library Manager or Arduino IDE:

| Library | Version | Purpose |
|---------|---------|---------|
| Blynk | ≥1.3.2 | IoT dashboard & control |
| ESP32Servo | ≥0.13.0 | Servo motor control |
| UniversalTelegramBot | ≥1.3.0 | Telegram notifications |
| ArduinoJson | **6.x** | JSON parsing (MUST be v6, NOT v7) |

> ⚠️ **Important**: ArduinoJson MUST be version 6.x. Version 7.x is NOT compatible.

---

## 🔌 Pin Connections

| GPIO Pin | Component | Direction |
|----------|-----------|-----------|
| 34 | PIR Motion Sensor | INPUT |
| 35 | IR Obstacle Sensor | INPUT |
| 18 | Servo Motor Signal | OUTPUT (PWM) |
| 19 | Active Buzzer | OUTPUT |
| 21 | Status LED | OUTPUT |

---

## ⚙️ Configuration

### Blynk Setup

1. Create a new project in the [Blynk Console](https://blynk.cloud/)
2. Add the following widgets and configure their virtual pins:

| Widget | Virtual Pin | Description |
|--------|-------------|-------------|
| LED | V0 | Intrusion status indicator |
| Button | V1 | Toggle buzzer ON/OFF |
| Button | V2 | Disable/Reset system |
| Gauge | V3 | Sensor activity level (0-100) |
| Display | V4 | Intrusion message text |

3. Update the credentials in the code:

```cpp
#define BLYNK_TEMPLATE_ID   "your_template_id"
#define BLYNK_TEMPLATE_NAME "Wildlife Protector"
#define BLYNK_AUTH_TOKEN    "your_auth_token"
```

### Telegram Setup

1. Open Telegram and search for **@BotFather**
2. Create a new bot: `/newbot`
3. Copy the **Bot Token**
4. Search for **@userinfobot** to get your **Chat ID**

Update the credentials:

```cpp
#define BOT_TOKEN  "your_bot_token"   // From BotFather
#define CHAT_ID    "your_chat_id"     // From userinfobot
```

### WiFi Configuration

```cpp
const char* WIFI_SSID     = "Your_WiFi_Name";
const char* WIFI_PASSWORD = "Your_WiFi_Password";
```

---

## 🔧 How It Works

### Detection Logic

```
┌─────────────┐     ┌──────────────┐     ┌─────────────────┐
│   PIR       │────▶│    Delay     │────▶│   IR Sensor     │
│  Motion    │     │  (500ms)     │     │   Confirmation  │
│  Detected   │     │              │     │                 │
└─────────────┘     └──────────────┘     └────────┬────────┘
                                                │
                     ┌──────────────────────────┘
                     ▼
            ┌─────────────────┐
            │ BOTH Triggered? │
            └────────┬────────┘
                     │
          ┌──────────┴──────────┐
          ▼                     ▼
        YES                    NO
         │                      │
         ▼                      ▼
┌─────────────────┐    ┌──────────────────┐
│  INTRUSION      │    │  False Alarm     │
│  CONFIRMED      │    │  (ignored)       │
└────────┬────────┘    └──────────────────┘
         │
         ▼
┌──────────────────────────────────────────────┐
│           ACTIVATE DETERRENTS                │
├──────────────────────────────────────────────┤
│ • Servo sweep (scare mechanism)              │
│ • Buzzer alarm pattern (6 beeps)             │
│ • LED rapid flashing                          │
│ • Blynk dashboard update                      │
│ • Telegram notification                       │
└──────────────────────────────────────────────┘
```

### Response Actions

1. **Servo Sweep**: Rotates from center (90°) → left (0°) → right (180°) → center
2. **Buzzer**: 6 beeps with 200ms ON / 150ms OFF pattern
3. **LED**: 10 rapid flashes at 100ms interval
4. **Blynk**: Updates LED widget, gauge to 100%, displays warning message
5. **Telegram**: Sends formatted alert with timestamp

### Cooldown System

- Minimum **30 seconds** between consecutive alerts
- Prevents notification spam during prolonged intrusions
- Auto-clears intrusion state when animal leaves

---

## 📝 Timing Constants

| Parameter | Value | Description |
|-----------|-------|-------------|
| `IR_CONFIRM_DELAY_MS` | 500ms | Delay between PIR and IR check |
| `ALERT_COOLDOWN_MS` | 30000ms | Minimum gap between alerts |
| `SERVO_SWEEP_DELAY` | 15ms | Servo step delay |
| `BUZZER_BEEP_ON` | 200ms | Buzzer ON duration |
| `BUZZER_BEEP_OFF` | 150ms | Buzzer OFF duration |
| `BUZZER_BEEP_COUNT` | 6 | Beeps per burst |
| `LED_FLASH_INTERVAL` | 100ms | LED flash half-period |
| `LED_FLASH_COUNT` | 10 | Flashes per event |

---

## 🚀 Installation

### Using PlatformIO

1. Clone or download this project
2. Open in PlatformIO IDE
3. Update credentials in `src/SmartWildlifeAlert.cpp`
4. Build and upload to ESP32:

```bash
pio run --target upload
```

### Using Arduino IDE

1. Install ESP32 board support via Board Manager
2. Install required libraries
3. Copy the code to a new sketch
4. Update credentials
5. Upload to ESP32

---

## 📱 Mobile App Usage

### Blynk Widget Functions

- **V0 (LED)**: Red indicator when intrusion detected
- **V1 (Button)**: Toggle buzzer on/off
- **V2 (Button)**: 
  - Press to disable system
  - Release to reset and re-enable
- **V3 (Gauge)**: Shows sensor activity (0-100)
- **V4 (Display)**: Shows system status messages

### Status Messages

| Message | Meaning |
|---------|---------|
| "System started - monitoring..." | Initial boot |
| "System OK - Monitoring active" | After reset |
| "⚠ Wildlife Detected!" | Intrusion confirmed |
| "All clear - monitoring..." | Animal has left |
| "System DISABLED" | Farmer disabled via Blynk |

---

## 🔍 Troubleshooting

### Common Issues

| Issue | Possible Cause | Solution |
|-------|----------------|----------|
| WiFi won't connect | Incorrect SSID/password | Verify credentials |
| No Telegram messages | Invalid Bot Token or Chat ID | Re-check with BotFather/userinfobot |
| False alarms frequent | PIR too sensitive | Adjust PIR sensitivity trimpot |
| Servo not moving | Incorrect PWM pin | Ensure using PWM-capable pin (GPIO 18) |
| Blynk not connecting | Wrong auth token | Verify Blynk template ID and token |
| Compile errors | Wrong ArduinoJson version | Use v6.x, not v7.x |

### Debugging

The code outputs debug messages to Serial Monitor at 115200 baud:

```bash
[PIR] Motion detected. Confirming with IR sensor...
[PIR] IR sensor clear – false alarm ignored.
>>> INTRUSION CONFIRMED – activating deterrents <<<
[Telegram] Alert sent successfully!
```

---

## 📂 Project Structure

```
WildelifeProtector/
├── include/
│   └── README.md
├── lib/
│   └── (dependencies)
├── src/
│   └── SmartWildlifeAlert.cpp    # Main application code
├── test/
│   └── README.md
├── platformio.ini                 # Project configuration
└── README.md                      # This file
```

---

## 📄 License

This project is open source and available under the MIT License.

---

## 👤 Author

Created for agricultural wildlife protection. Feel free to contribute and improve!

---

## 🙏 Acknowledgments

- [Blynk](https://blynk.io/) - IoT platform
- [ESP32](https://www.espressif.com/) - Hardware platform
- Community contributors and testers


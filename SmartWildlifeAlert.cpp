/*
 * ============================================================
 *   SMART WILDLIFE INTRUSION ALERT SYSTEM FOR AGRICULTURE
 *   Platform  : ESP32 DevKit v1
 *   Libraries : Blynk @ ^1.3.2
 *               ESP32Servo @ ^0.13.0
 *               UniversalTelegramBot @ ^1.3.0
 *               ArduinoJson @ ^6.21.5  ← MUST be v6, not v7
 * ============================================================
 *
 *  HOW IT WORKS
 *  ─────────────────────────────────────────────────────────
 *  1. PIR sensor detects motion (Layer-1 detection).
 *  2. After a short confirm delay, IR sensor checks for a
 *     solid object (Layer-2 confirmation → reduces false alarms).
 *  3. If BOTH sensors agree → INTRUSION CONFIRMED:
 *       • Servo sweeps left/right (scare mechanism)
 *       • Buzzer sounds alarm pattern
 *       • LED flashes rapidly
 *       • Blynk dashboard is updated (LED widget + display)
 *       • Telegram message sent to farmer
 *  4. Farmer can silence / reset the system via Blynk buttons.
 *
 *  BLYNK VIRTUAL PINS
 *  ─────────────────────────────────────────────────────────
 *  V0  – LED widget      (intrusion status indicator)
 *  V1  – Button widget   (toggle Buzzer ON/OFF)
 *  V2  – Button widget   (disable / reset deterrent)
 *  V3  – Gauge widget    (sensor activity level 0-100)
 *  V4  – Display widget  (intrusion message text)
 */

// ──────────────────────────────────────────────────────────
//  BLYNK CREDENTIALS  (must come BEFORE Blynk headers)
// ──────────────────────────────────────────────────────────
#define BLYNK_TEMPLATE_ID   "TMPL36ydDv0_n"
#define BLYNK_TEMPLATE_NAME "Wildlife Protector"
#define BLYNK_AUTH_TOKEN    "MELjdMvAEUXmgyR_Qqnz0DWso8NOnxCu"

// ──────────────────────────────────────────────────────────
//  LIBRARY INCLUDES
// ──────────────────────────────────────────────────────────
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <BlynkSimpleEsp32.h>
#include <ESP32Servo.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>          // Must be v6 — see platformio.ini

// ──────────────────────────────────────────────────────────
//  WiFi CREDENTIALS
// ──────────────────────────────────────────────────────────
const char* WIFI_SSID     = "";
const char* WIFI_PASSWORD = "";

// ──────────────────────────────────────────────────────────
//  TELEGRAM CREDENTIALS
//  → Create a bot via @BotFather → copy token below
//  → Get your Chat ID via @userinfobot
// ──────────────────────────────────────────────────────────
#define BOT_TOKEN  ""   // ← replace this
#define CHAT_ID    ""     // ← replace this

// ──────────────────────────────────────────────────────────
//  GPIO PIN ASSIGNMENTS
// ──────────────────────────────────────────────────────────
#define PIN_PIR       34   // PIR motion sensor  (INPUT only pin)
#define PIN_IR        35   // IR obstacle sensor (INPUT only pin)
#define PIN_SERVO     18   // Servo motor signal (PWM capable)
#define PIN_BUZZER    19   // Active buzzer
#define PIN_LED       21   // Status LEDB 

// ──────────────────────────────────────────────────────────
//  TIMING CONSTANTS  (milliseconds)
// ──────────────────────────────────────────────────────────
#define IR_CONFIRM_DELAY_MS   500    // Wait before reading IR after PIR fires
#define ALERT_COOLDOWN_MS   30000    // Minimum gap between repeated alerts (30 s)
#define SERVO_SWEEP_DELAY    15      // ms between each 1° servo step
#define BUZZER_BEEP_ON       200     // Buzzer ON duration per beep (ms)
#define BUZZER_BEEP_OFF      150     // Buzzer OFF duration per beep (ms)
#define BUZZER_BEEP_COUNT      6     // Number of beeps per alarm burst
#define LED_FLASH_INTERVAL   100     // LED flash half-period (ms)
#define LED_FLASH_COUNT       10     // Flashes per intrusion event

// ──────────────────────────────────────────────────────────
//  GLOBAL OBJECTS
// ──────────────────────────────────────────────────────────
WiFiClientSecure     secureClient;
UniversalTelegramBot telegramBot(BOT_TOKEN, secureClient);
Servo                scarecrowServo;

// ──────────────────────────────────────────────────────────
//  STATE VARIABLES
// ──────────────────────────────────────────────────────────
bool systemEnabled   = true;   // Can be disabled from Blynk (V2)
bool buzzerEnabled   = true;   // Can be toggled from Blynk (V1)
bool intrusionActive = false;  // Is there a live intrusion?
bool alertSent       = false;  // Was notification sent for this event?

unsigned long lastAlertTime   = 0;  // Timestamp of last confirmed alert
unsigned long lastBlynkUpdate = 0;  // Timestamp of last gauge push

int sensorActivity = 0;   // 0–100 value sent to Blynk gauge (V3)

// ──────────────────────────────────────────────────────────
//  BLYNK VIRTUAL PIN HANDLERS
// ──────────────────────────────────────────────────────────

// V1 – Buzzer toggle button (1 = ON, 0 = OFF)
BLYNK_WRITE(V1) {
  buzzerEnabled = param.asInt();
  Serial.printf("[Blynk] Buzzer %s\n", buzzerEnabled ? "ENABLED" : "DISABLED");
}

// V2 – System disable / reset button
BLYNK_WRITE(V2) {
  int val = param.asInt();
  if (val == 0) {
    // Button released → reset everything and re-enable monitoring
    systemEnabled   = true;
    intrusionActive = false;
    alertSent       = false;
    sensorActivity  = 0;
    digitalWrite(PIN_LED,    LOW);
    digitalWrite(PIN_BUZZER, LOW);
    scarecrowServo.write(90);                              // return servo to neutral
    Blynk.virtualWrite(V0, 0);                            // turn off LED widget
    Blynk.virtualWrite(V3, 0);                            // reset gauge
    Blynk.virtualWrite(V4, "System OK - Monitoring active");
    Serial.println("[Blynk] System RESET & re-enabled");
  } else {
    // Button pressed → disable deterrent system
    systemEnabled   = false;
    intrusionActive = false;
    digitalWrite(PIN_BUZZER, LOW);
    Serial.println("[Blynk] System DISABLED by farmer");
  }
}

// ──────────────────────────────────────────────────────────
//  HELPER – BUZZER ALARM BURST
// ──────────────────────────────────────────────────────────
void soundAlarm() {
  if (!buzzerEnabled) return;
  for (int i = 0; i < BUZZER_BEEP_COUNT; i++) {
    digitalWrite(PIN_BUZZER, HIGH);
    delay(BUZZER_BEEP_ON);
    digitalWrite(PIN_BUZZER, LOW);
    delay(BUZZER_BEEP_OFF);
  }
}

// ──────────────────────────────────────────────────────────
//  HELPER – LED FLASH BURST
// ──────────────────────────────────────────────────────────
void flashLED() {
  for (int i = 0; i < LED_FLASH_COUNT; i++) {
    digitalWrite(PIN_LED, HIGH);
    delay(LED_FLASH_INTERVAL);
    digitalWrite(PIN_LED, LOW);
    delay(LED_FLASH_INTERVAL);
  }
}

// ──────────────────────────────────────────────────────────
//  HELPER – SERVO SWEEP (scare mechanism)
//  Moves: neutral(90°) → left(0°) → right(180°) → neutral(90°)
// ──────────────────────────────────────────────────────────
void sweepServo() {
  for (int pos = 90; pos >= 0; pos--) {
    scarecrowServo.write(pos);
    delay(SERVO_SWEEP_DELAY);
  }
  for (int pos = 0; pos <= 180; pos++) {
    scarecrowServo.write(pos);
    delay(SERVO_SWEEP_DELAY);
  }
  for (int pos = 180; pos >= 90; pos--) {
    scarecrowServo.write(pos);
    delay(SERVO_SWEEP_DELAY);
  }
}

// ──────────────────────────────────────────────────────────
//  HELPER – SEND TELEGRAM ALERT
// ──────────────────────────────────────────────────────────
void sendTelegramAlert() {
  String msg  = "🚨 *WILDLIFE ALERT* 🚨\n\n";
  msg += "Wildlife detected in farm area!\n";
  msg += "📍 Both PIR + IR sensors triggered.\n";
  msg += "⏰ Time since boot: " + String(millis() / 1000) + "s\n";
  msg += "\nLog into Blynk app to reset the system.";

  bool sent = telegramBot.sendMessage(CHAT_ID, msg, "Markdown");
  if (sent) {
    Serial.println("[Telegram] Alert sent successfully!");
  } else {
    Serial.println("[Telegram] FAILED to send. Check BOT_TOKEN and CHAT_ID.");
  }
}

// ──────────────────────────────────────────────────────────
//  HELPER – TRIGGER FULL INTRUSION RESPONSE
// ──────────────────────────────────────────────────────────
void handleIntrusion() {
  Serial.println(">>> INTRUSION CONFIRMED – activating deterrents <<<");
  intrusionActive = true;

  // Update Blynk dashboard immediately
  Blynk.virtualWrite(V0, 255);                     // LED widget ON (red)
  Blynk.virtualWrite(V4, "⚠ Wildlife Detected!"); // display widget message
  Blynk.virtualWrite(V3, 100);                     // gauge to maximum

  // Send one-time notifications (guarded by alertSent flag)
  if (!alertSent) {
    sendTelegramAlert();
    alertSent     = true;
    lastAlertTime = millis();
  }

  // Activate physical deterrents
  sweepServo();   // rotate scare mechanism
  flashLED();     // flash warning LED
  soundAlarm();   // sound buzzer
}

// ──────────────────────────────────────────────────────────
//  SETUP
// ──────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  Serial.println("\n=== Smart Wildlife Intrusion Alert System ===");

  // Configure pin directions
  pinMode(PIN_PIR,    INPUT);
  pinMode(PIN_IR,     INPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED,    OUTPUT);

  // Ensure outputs start LOW (safe state)
  digitalWrite(PIN_BUZZER, LOW);
  digitalWrite(PIN_LED,    LOW);

  // Attach servo and move to neutral position
  scarecrowServo.attach(PIN_SERVO, 500, 2400);  // pulse width: 500–2400 µs
  scarecrowServo.write(90);                     // 90° = neutral centre
  delay(500);

  // Connect to WiFi
  Serial.printf("Connecting to WiFi: %s", WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  int retries = 0;
  while (WiFi.status() != WL_CONNECTED && retries < 30) {
    delay(500);
    Serial.print(".");
    retries++;
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("\nWiFi connected! IP: %s\n", WiFi.localIP().toString().c_str());
  } else {
    Serial.println("\n[ERROR] WiFi failed. Restarting in 3s...");
    delay(3000);
    ESP.restart();
  }

  // Allow Telegram HTTPS without full certificate chain validation
  // (acceptable for prototypes; use a proper CA cert in production)
  secureClient.setInsecure();

  // Connect to Blynk cloud and initialise dashboard widgets
  Blynk.begin(BLYNK_AUTH_TOKEN, WIFI_SSID, WIFI_PASSWORD);
  Blynk.virtualWrite(V0, 0);
  Blynk.virtualWrite(V3, 0);
  Blynk.virtualWrite(V4, "System started - monitoring...");

  Serial.println("Setup complete. Monitoring farm...\n");
}

// ──────────────────────────────────────────────────────────
//  MAIN LOOP
// ──────────────────────────────────────────────────────────
void loop() {
  Blynk.run();   // Must be called regularly to maintain cloud connection

  // If farmer has disabled the system via Blynk, skip all detection
  if (!systemEnabled) {
    delay(200);
    return;
  }

  // ── LAYER 1: Read PIR motion sensor ──
  bool pirDetected = digitalRead(PIN_PIR);   // HIGH = motion detected

  if (pirDetected) {
    Serial.println("[PIR] Motion detected. Confirming with IR sensor...");

    // Brief pause to let the animal move into IR sensor range
    delay(IR_CONFIRM_DELAY_MS);

    // ── LAYER 2: Read IR obstacle sensor ──
    // FC-51 is ACTIVE LOW: LOW = object present, HIGH = path clear
    bool irDetected = (digitalRead(PIN_IR) == LOW);

    if (irDetected) {
      // Both sensors triggered → confirmed intrusion
      unsigned long now           = millis();
      bool          cooldownDone  = (now - lastAlertTime) > ALERT_COOLDOWN_MS;

      if (!intrusionActive || cooldownDone) {
        if (cooldownDone) {
          alertSent = false;   // allow fresh notification for new intrusion event
        }
        handleIntrusion();
      } else {
        // Still within cooldown window — keep deterrents running silently
        soundAlarm();
        flashLED();
      }

      sensorActivity = 100;   // max gauge reading

    } else {
      // PIR fired but IR is clear → likely a false alarm (insect, wind, bird)
      Serial.println("[PIR] IR sensor clear – false alarm ignored.");

      // FIX: bump gauge slightly (was incorrectly decaying before)
      sensorActivity = min(sensorActivity + 20, 60);
    }

  } else {
    // No motion detected at all
    if (intrusionActive && (millis() - lastAlertTime > ALERT_COOLDOWN_MS)) {
      // Animal has left — auto-clear the intrusion state
      intrusionActive = false;
      alertSent       = false;
      digitalWrite(PIN_LED,    LOW);
      digitalWrite(PIN_BUZZER, LOW);
      Blynk.virtualWrite(V0, 0);
      Blynk.virtualWrite(V4, "All clear - monitoring...");
      Serial.println("[System] Area cleared. Resuming normal monitoring.\n");
    }

    // Slowly decay the gauge back to zero when idle
    sensorActivity = max(sensorActivity - 2, 0);
  }

  // Push gauge update to Blynk every 2 seconds (rate-limit to avoid flooding)
  if (millis() - lastBlynkUpdate > 2000) {
    Blynk.virtualWrite(V3, sensorActivity);
    lastBlynkUpdate = millis();
  }

  delay(300);   // Main loop runs at ~3 Hz
}
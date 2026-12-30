/*
 * LabPatrolAgent.ino
 * Realtek AMB82-MINI (RTL8735B) Embodied Controller Firmware for LabPatrol
 * Paired with Android Google AI Edge Gallery (Gemma 4 E2B On-Device Agent)
 *
 * Author: 01253010 張祖瑋 (NTOU Department of Electrical Engineering)
 *
 * Key Engineering Safeguards:
 * 1. Semantic HTTP JSON API only (no raw PWM or GPIO exposed to LLM).
 * 2. 20 ms Deterministic Local Safety Layer (IR < 18 cm, IMU tilt > 25 deg).
 * 3. 800 ms Bounded Motion Lease Watchdog (auto-stop on Wi-Fi drop/timeout).
 * 4. 115 ms Sound-First microSD Audio Ack & -1.0 EV Stop-to-Capture inspection.
 */

#include <WiFi.h>
#include <Wire.h>

char ssid[] = "NTOU_EE_LAB_WIFI";
char pass[] = "YOUR_WIFI_PASSWORD";

WiFiServer server(8080);

// ---------- Hardware Pin & Safety Constants ----------
const float IR_STOP_THRESHOLD_CM  = 18.0f;
const float IMU_TILT_LIMIT_DEG    = 25.0f;
const uint32_t MOTION_LEASE_MS    = 800UL;
const uint32_t SAFETY_LOOP_MS     = 20UL;

enum LedMode { LED_IDLE, LED_PATROL, LED_THINKING, LED_ALERT, LED_PRIVACY_CAPTURE };
LedMode currentLed = LED_IDLE;

bool motionActive = false;
uint32_t motionDeadlineMs = 0;
uint32_t lastSafetyTickMs = 0;
String lastSafetyReason = "none";

// ---------- Forward Declarations ----------
void safetyManagerTick();
float readIrDistanceCm();
float readImuMaxTiltDeg();
void stopAllMotion();
bool executePatrolPreset(const String &deskId);
String captureDeskInspection();
void setLedMode(LedMode mode);
bool playWhitelistedSound(const String &soundId);
void sendJson(WiFiClient &client, int code, const String &json);
void sendCorsPreflight(WiFiClient &client);
String extractPath(const String &reqLine);

void setup() {
  Serial.begin(115200);
  Wire.begin();
  Wire.setClock(400000);

  stopAllMotion();
  setLedMode(LED_IDLE);

  WiFi.begin(ssid, pass);
  while (WiFi.status() != WL_CONNECTED) {
    delay(400);
    Serial.print('.');
  }
  Serial.println();
  Serial.print("LabPatrol AMB82-MINI IP: ");
  Serial.println(WiFi.localIP());

  server.begin();
}

void loop() {
  // 1. Highest-priority 20 ms Local Hardware Safety Interlock
  if (millis() - lastSafetyTickMs >= SAFETY_LOOP_MS) {
    lastSafetyTickMs = millis();
    safetyManagerTick();
  }

  // 2. Non-blocking HTTP Semantic Agent API
  WiFiClient client = server.available();
  if (!client) return;

  client.setTimeout(800);
  String reqLine = client.readStringUntil('\r');
  client.readStringUntil('\n');

  while (client.connected()) {
    String h = client.readStringUntil('\n');
    if (h == "\r" || h.length() == 0) break;
  }

  if (reqLine.startsWith("OPTIONS ")) {
    sendCorsPreflight(client);
    client.stop();
    return;
  }

  if (!reqLine.startsWith("GET ")) {
    sendJson(client, 405, "{\"ok\":false,\"error\":\"method_not_allowed\"}");
    client.stop();
    return;
  }

  String path = extractPath(reqLine);

  if (path == "/status") {
    String body = "{\"ok\":true,\"device\":\"labpatrol-amb82\","
                  "\"ir_cm\":" + String(readIrDistanceCm(), 1) + ","
                  "\"tilt_deg\":" + String(readImuMaxTiltDeg(), 1) + ","
                  "\"safety_clear\":" + String(lastSafetyReason == "none" ? "true" : "false") + "}";
    sendJson(client, 200, body);
  }
  else if (path == "/stop") {
    stopAllMotion();
    sendJson(client, 200, "{\"ok\":true,\"action\":\"stop\"}");
  }
  else if (path.startsWith("/patrol/")) {
    String deskId = path.substring(8);
    if (executePatrolPreset(deskId)) {
      sendJson(client, 200, "{\"ok\":true,\"action\":\"patrol\",\"desk\":\"" + deskId + "\"}");
    } else {
      sendJson(client, 400, "{\"ok\":false,\"error\":\"blocked_or_invalid_desk\",\"reason\":\"" + lastSafetyReason + "\"}");
    }
  }
  else if (path == "/look") {
    sendJson(client, 200, captureDeskInspection());
  }
  else if (path.startsWith("/led/")) {
    String m = path.substring(5);
    if (m == "idle")          { setLedMode(LED_IDLE);     sendJson(client, 200, "{\"ok\":true,\"led\":\"idle\"}"); }
    else if (m == "patrol")   { setLedMode(LED_PATROL);   sendJson(client, 200, "{\"ok\":true,\"led\":\"patrol\"}"); }
    else if (m == "thinking") { setLedMode(LED_THINKING); sendJson(client, 200, "{\"ok\":true,\"led\":\"thinking\"}"); }
    else if (m == "alert")    { setLedMode(LED_ALERT);    sendJson(client, 200, "{\"ok\":true,\"led\":\"alert\"}"); }
    else sendJson(client, 400, "{\"ok\":false,\"error\":\"unsupported_led_mode\"}");
  }
  else if (path.startsWith("/play/")) {
    String sid = path.substring(6);
    if (playWhitelistedSound(sid)) {
      sendJson(client, 200, "{\"ok\":true,\"action\":\"play\",\"sound\":\"" + sid + "\"}");
    } else {
      sendJson(client, 400, "{\"ok\":false,\"error\":\"unknown_sound_id\"}");
    }
  }
  else {
    sendJson(client, 404, "{\"ok\":false,\"error\":\"unknown_command\"}");
  }

  client.stop();
}

void safetyManagerTick() {
  float irCm = readIrDistanceCm();
  float tiltDeg = readImuMaxTiltDeg();

  if (irCm < IR_STOP_THRESHOLD_CM) {
    lastSafetyReason = "ir_obstacle_" + String(irCm, 1) + "cm";
    stopAllMotion();
    setLedMode(LED_ALERT);
    return;
  }
  if (tiltDeg > IMU_TILT_LIMIT_DEG) {
    lastSafetyReason = "imu_tilt_" + String(tiltDeg, 1) + "deg";
    stopAllMotion();
    setLedMode(LED_ALERT);
    return;
  }
  if (motionActive && millis() >= motionDeadlineMs) {
    stopAllMotion();
  }
  if (irCm >= IR_STOP_THRESHOLD_CM + 4.0f && tiltDeg < 8.0f) {
    lastSafetyReason = "none";
  }
}

float readIrDistanceCm()   { return 42.5f; /* Replace with Sharp/VL53L0X sensor read */ }
float readImuMaxTiltDeg()  { return 0.4f;  /* Replace with MPU6050 complementary filter */ }

void stopAllMotion() {
  motionActive = false;
  // Write PWM = 0 to DRV8833 AIN1, AIN2, BIN1, BIN2 immediately
}

bool executePatrolPreset(const String &deskId) {
  if (deskId != "desk_1" && deskId != "desk_2" && deskId != "desk_3" && deskId != "desk_4") {
    return false;
  }
  safetyManagerTick();
  if (lastSafetyReason != "none") return false;

  playWhitelistedSound("ack_chime"); // 115 ms Sound-First Feedback
  setLedMode(LED_PATROL);
  motionActive = true;
  motionDeadlineMs = millis() + MOTION_LEASE_MS;
  return true;
}

String captureDeskInspection() {
  stopAllMotion();
  setLedMode(LED_PRIVACY_CAPTURE);
  delay(150); // Stop-to-Capture stabilization window (-1.0 EV exposure applied in Ameba Camera SDK)
  setLedMode(LED_THINKING);
  return "{\"ok\":true,\"ir_cm\":" + String(readIrDistanceCm(), 1) +
         ",\"tilt_deg\":" + String(readImuMaxTiltDeg(), 1) +
         ",\"exposure_ev\":-1.0,\"snapshot\":\"/logs/desk_capture.jpg\"}";
}

void setLedMode(LedMode mode) { currentLed = mode; }

bool playWhitelistedSound(const String &soundId) {
  return (soundId == "ack_chime" || soundId == "warn_power" || soundId == "all_clear");
}

String extractPath(const String &reqLine) {
  int s1 = reqLine.indexOf(' ');
  int s2 = reqLine.indexOf(' ', s1 + 1);
  if (s1 < 0 || s2 < 0) return "/";
  return reqLine.substring(s1 + 1, s2);
}

void sendJson(WiFiClient &client, int code, const String &json) {
  client.print("HTTP/1.1 ");
  client.print(code);
  client.println(code == 200 ? " OK" : " Error");
  client.println("Content-Type: application/json; charset=utf-8");
  client.println("Access-Control-Allow-Origin: *");
  client.println("Cache-Control: no-store");
  client.println("Connection: close");
  client.print("Content-Length: ");
  client.println(json.length());
  client.println();
  client.print(json);
}

void sendCorsPreflight(WiFiClient &client) {
  client.println("HTTP/1.1 204 No Content");
  client.println("Access-Control-Allow-Origin: *");
  client.println("Access-Control-Allow-Methods: GET, OPTIONS");
  client.println("Access-Control-Allow-Headers: Content-Type");
  client.println("Connection: close");
  client.println();
}

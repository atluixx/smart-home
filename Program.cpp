#include "Program.h"
#include "Devices.h"
#include "WebUI.h"
#include "Utils.h"

#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <ESP32Servo.h>
#include <LiquidCrystal_I2C.h>
#include <dht11.h>
#include "MFRC522_I2C.h"
#include <BuzzerESP32.h>
#include <Adafruit_NeoPixel.h>

/* =====================================================
   Objects
   ===================================================== */
static Servo doorServo, windowServo;
static LiquidCrystal_I2C lcd(Devices::LCD_ADDR, 16, 2);
static dht11 dht;
static WiFiServer server(80);
static MFRC522 rfid(Devices::RFID_ADDR);
static BuzzerESP32 buzzer(Devices::BUZZER);
static Adafruit_NeoPixel strip(Devices::NEO_COUNT, Devices::NEO_PIN, NEO_GRB + NEO_KHZ800);

/* =====================================================
   LED palette (index synced with UI)
   ===================================================== */
struct LedColor {
  const char* name;
  uint8_t r, g, b;
};
static LedColor LED_COLORS[] = {
  { "spenta", 0, 0, 0 },
  { "red", 255, 0, 0 },
  { "viola", 180, 0, 255 },
  { "blue", 0, 0, 255 },
  { "green", 0, 255, 0 },
  { "yellow", 255, 255, 0 },
  { "white", 255, 255, 255 },
};
static constexpr uint8_t LED_COLOR_COUNT = sizeof(LED_COLORS) / sizeof(LED_COLORS[0]);

/* =====================================================
   State
   ===================================================== */
static uint8_t fan_mode = 0;   // 0..3
static uint8_t light_idx = 0;  // 0..LED_COLOR_COUNT-1

static bool door_open = false;
static bool win_open = true;
static bool window_auto = true;  // true = rain controls window
static bool window_closed_by_rain = false;

static bool gas_alarm = false;
static bool buzzer_on = false;
static bool motion = false;

static int tempC = 0;
static int humP = 0;

static int rainRaw = 0;
static bool rainWet = false;

static uint32_t doorOpenUntil = 0;    // ms (0=no timer)
static char lcd_custom[192] = { 0 };  // optional user message (safe fixed buffer)

/* =====================================================
   Graph history (60 points)
   ===================================================== */
static constexpr uint8_t HIST_N = 60;
static int8_t histT[HIST_N]{ 0 };
static int8_t histH[HIST_N]{ 0 };
static uint16_t histR[HIST_N]{ 0 };
static uint8_t histHead = 0;
static uint32_t histTick = 0;

/* =====================================================
   RFID log (ring buffer)
   timestamp = uptime seconds -> "HH:MM:SS"
   ===================================================== */
struct RfidEvent {
  char uid[24];
  bool ok;
  uint32_t ts;  // uptime seconds
};
static constexpr uint8_t RFID_LOG_N = 20;
static RfidEvent rlog[RFID_LOG_N];
static uint8_t rlogCount = 0;
static uint8_t rlogHead = 0;

static void rlogPush(const char* uid, bool ok) {
  strncpy(rlog[rlogHead].uid, uid, sizeof(rlog[rlogHead].uid) - 1);
  rlog[rlogHead].uid[sizeof(rlog[rlogHead].uid) - 1] = 0;
  rlog[rlogHead].ok = ok;
  rlog[rlogHead].ts = (uint32_t)(millis() / 1000);

  rlogHead = (rlogHead + 1) % RFID_LOG_N;
  if (rlogCount < RFID_LOG_N) rlogCount++;
}

/* =====================================================
   Helpers (actuators)
   ===================================================== */
static void ledApply() {
  LedColor& c = LED_COLORS[light_idx];
  uint32_t col = strip.Color(c.r, c.g, c.b);
  for (uint16_t i = 0; i < strip.numPixels(); i++) strip.setPixelColor(i, col);
  strip.show();
}

static void fanApply() {
  // Enable + PWM on FAN_PWM
  static const uint8_t pwm[4] = { 0, 110, 170, 230 };
  digitalWrite(Devices::FAN_EN, fan_mode ? HIGH : LOW);
  ledcWrite(Devices::FAN_PWM, pwm[fan_mode]);
}

static void doorOpenFor(uint32_t ms) {
  door_open = true;
  doorServo.write(120);
  doorOpenUntil = millis() + ms;
}

static void doorCloseNow() {
  door_open = false;
  doorServo.write(0);
  doorOpenUntil = 0;
}

static void windowOpenNow() {
  win_open = true;
  windowServo.write(120);
}

static void windowCloseNow() {
  win_open = false;
  windowServo.write(0);
}

/* =====================================================
   LCD helpers
   ===================================================== */
static void lcdWrite2(const char* l1, const char* l2) {
  lcd.clear();
  lcd.setCursor(0, 0);
  for (int i = 0; i < 16 && l1[i]; i++) lcd.print(l1[i]);
  lcd.setCursor(0, 1);
  for (int i = 0; i < 16 && l2[i]; i++) lcd.print(l2[i]);
}

static void lcdWrite2Str(const String& a, const String& b) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(a.substring(0, 16));
  lcd.setCursor(0, 1);
  lcd.print(b.substring(0, 16));
}

/* =====================================================
   UID formatting
   ===================================================== */
static void uidToStr(const MFRC522::Uid& u, char* out, size_t outlen) {
  // "143-49-1-16" etc.
  out[0] = 0;
  for (byte i = 0; i < u.size && i < 10; i++) {
    char buf[6];
    snprintf(buf, sizeof(buf), "%u", (unsigned)u.uidByte[i]);
    if (i > 0) strncat(out, "-", outlen - 1 - strlen(out));
    strncat(out, buf, outlen - 1 - strlen(out));
  }
}

/* =====================================================
   Button edge + debounce
   ===================================================== */
static bool edgePress(uint8_t pin) {
  // INPUT_PULLUP: pressed = LOW
  static uint32_t lastMs[40]{ 0 };
  static uint8_t lastSt[40]{ 0 };
  if (pin >= 40) return false;

  uint8_t st = digitalRead(pin);
  uint32_t now = millis();
  bool pressed = false;

  // detect falling edge with debounce (35ms)
  if (lastSt[pin] == HIGH && st == LOW && (now - lastMs[pin] > 35)) {
    pressed = true;
    lastMs[pin] = now;
  }
  lastSt[pin] = st;
  return pressed;
}

/* =====================================================
   Non-blocking gas buzzer pattern
   beep, pause, pause, beep...
   800ms cycle: 0..160 ON, 160..800 OFF
   ===================================================== */
static void gasBuzzerTask() {
  gas_alarm = (digitalRead(Devices::GAS_PIN) == LOW);  // common on kits
  if (!gas_alarm) {
    buzzer.playTone(0, 0);
    buzzer_on = false;
    return;
  }

  uint32_t phase = millis() % 800;
  if (phase < 160) {
    buzzer_on = true;
    buzzer.playTone(700, 120);  // low tone
  } else {
    buzzer_on = false;
    buzzer.playTone(0, 0);
  }
}

/* =====================================================
   Rain task
   Typical: wet => lower reading (tune threshold)
   ===================================================== */
static void rainTask() {
  rainRaw = analogRead(Devices::RAIN_PIN);
  rainWet = (rainRaw >= Devices::RAIN_WET_THRESHOLD);

  if (!window_auto) return;

  if (rainWet && win_open) {
    windowCloseNow();
    window_closed_by_rain = true;
  }

  if (!rainWet && window_closed_by_rain) {
    windowOpenNow();
    window_closed_by_rain = false;
  }
}




/* =====================================================
   Door autoclose task
   ===================================================== */
static void doorAutoCloseTask() {
  if (door_open && doorOpenUntil && (int32_t)(millis() - doorOpenUntil) >= 0) {
    doorCloseNow();
  }
}

/* =====================================================
   Sensors (DHT, PIR) + history
   ===================================================== */
static void sensorsTask() {
  motion = digitalRead(Devices::PIR_PIN);
  digitalWrite(Devices::PIR_LED, motion);

  static uint32_t dhtT = 0;
  if (millis() - dhtT > 1000) {
    dhtT = millis();
    if (dht.read(Devices::DHT_PIN) == 0) {
      tempC = dht.temperature;
      humP = dht.humidity;
    }
  }

  if (millis() - histTick > 1000) {
    histTick = millis();
    histT[histHead] = (int8_t)constrain(tempC, -50, 80);
    histH[histHead] = (int8_t)constrain(humP, 0, 100);
    histR[histHead] = (uint16_t)constrain(rainRaw, 0, 4095);
    histHead = (histHead + 1) % HIST_N;
  }
}

/* =====================================================
   RFID task
   ===================================================== */
static void rfidTask() {
  if (!rfid.PICC_IsNewCardPresent()) return;
  if (!rfid.PICC_ReadCardSerial()) return;

  char uid[24];
  uidToStr(rfid.uid, uid, sizeof(uid));

  bool ok = true;
  for (byte i = 0; i < 4; i++) {
    if (rfid.uid.uidByte[i] != Devices::UID_OK[i]) ok = false;
  }

  rlogPush(uid, ok);

  if (ok) {
    doorOpenFor(Devices::DOOR_AUTO_MS);
  }

  rfid.PICC_HaltA();
}

/* =====================================================
   LCD rotation task
   ===================================================== */
static void lcdTask() {
  static uint32_t t = 0;
  static uint8_t page = 0;

  // Custom message mode: rotate through 16x2 chunks
  if (lcd_custom[0]) {
    static uint16_t idx = 0;
    if (millis() - t < 1400) return;
    t = millis();

    char l1[17]{ 0 }, l2[17]{ 0 };
    size_t len = strlen(lcd_custom);

    for (int i = 0; i < 16; i++) {
      size_t p = idx + i;
      l1[i] = (p < len) ? lcd_custom[p] : ' ';
    }
    for (int i = 0; i < 16; i++) {
      size_t p = idx + 16 + i;
      l2[i] = (p < len) ? lcd_custom[p] : ' ';
    }

    lcdWrite2(l1, l2);
    idx += 32;
    if (idx >= len) idx = 0;
    return;
  }

  // Auto pages
  if (millis() - t < 3500) return;
  t = millis();
  page = (page + 1) % 4;

  if (page == 0) {
    char a[17], b[17];
    snprintf(a, sizeof(a), "T: %dC", tempC);
    snprintf(b, sizeof(b), "H: %d%%", humP);
    lcdWrite2(a, b);
  } else if (page == 1) {
    lcdWrite2("Connect to", "Dashboard");
  } else if (page == 2) {
    lcdWrite2("Don Orione Fano", "Smart Home");
  } else {
    lcdWrite2("WiFi: ESP32-CASA", "IP:192.168.4.1");
  }
}

/* =====================================================
   HTTP parsing (safe, consistent)
   - reads request line
   - reads headers until blank line
   - reads body if Content-Length present
   Supports:
     GET  /               -> HTML
     GET  /api/state      -> JSON
     POST /api/door       -> v=0|1 (&ms=xxxx optional)
     POST /api/window     -> v=0|1
     POST /api/fan        -> v=0..3
     POST /api/lights     -> v=0..LED_COLOR_COUNT-1
     POST /api/lcd        -> text=...
     POST /api/lcd/clear  -> x=1
   ===================================================== */
static int kvGetInt(const char* body, const char* key, int def) {
  // parse x-www-form-urlencoded "k=v&k2=v2"
  const size_t klen = strlen(key);
  const char* p = body;
  while (p && *p) {
    const char* eq = strchr(p, '=');
    if (!eq) break;
    const char* amp = strchr(p, '&');
    size_t nkey = (size_t)(eq - p);
    if (nkey == klen && strncmp(p, key, klen) == 0) {
      // value is eq+1..amp-1
      char tmp[16]{ 0 };
      size_t nval = amp ? (size_t)(amp - (eq + 1)) : strlen(eq + 1);
      nval = min(nval, sizeof(tmp) - 1);
      memcpy(tmp, eq + 1, nval);
      return atoi(tmp);
    }
    p = amp ? amp + 1 : nullptr;
  }
  return def;
}

static void kvGetStr(const char* body, const char* key, char* out, size_t outlen) {
  out[0] = 0;
  const size_t klen = strlen(key);
  const char* p = body;
  while (p && *p) {
    const char* eq = strchr(p, '=');
    if (!eq) break;
    const char* amp = strchr(p, '&');
    size_t nkey = (size_t)(eq - p);
    if (nkey == klen && strncmp(p, key, klen) == 0) {
      // value
      size_t nval = amp ? (size_t)(amp - (eq + 1)) : strlen(eq + 1);
      nval = min(nval, outlen - 1);
      memcpy(out, eq + 1, nval);
      out[nval] = 0;
      return;
    }
    p = amp ? amp + 1 : nullptr;
  }
}

static void httpSend(WiFiClient& c, const char* ct, const char* body) {
  c.print("HTTP/1.1 200 OK\r\n");
  c.print("Connection: close\r\n");
  c.print("Cache-Control: no-store\r\n");
  c.print("Content-Type: ");
  c.print(ct);
  c.print("\r\n\r\n");
  c.print(body);
}

static void httpSendStr(WiFiClient& c, const char* ct, const String& body) {
  c.print("HTTP/1.1 200 OK\r\n");
  c.print("Connection: close\r\n");
  c.print("Cache-Control: no-store\r\n");
  c.print("Content-Type: ");
  c.print(ct);
  c.print("\r\n\r\n");
  c.print(body);
}

static void httpTask() {
  WiFiClient c = server.available();
  if (!c) return;

  c.setTimeout(120);

  // Read request line
  char line[160]{ 0 };
  size_t n = c.readBytesUntil('\n', line, sizeof(line) - 1);
  if (n == 0) {
    c.stop();
    return;
  }
  // line includes \r sometimes
  for (size_t i = 0; i < n; i++)
    if (line[i] == '\r') line[i] = 0;

  // Parse method + path
  char method[8]{ 0 }, path[96]{ 0 };
  sscanf(line, "%7s %95s", method, path);

  // Read headers, find Content-Length
  int contentLen = 0;
  while (true) {
    char h[160]{ 0 };
    size_t hn = c.readBytesUntil('\n', h, sizeof(h) - 1);
    if (hn == 0) break;
    for (size_t i = 0; i < hn; i++)
      if (h[i] == '\r') h[i] = 0;
    if (h[0] == 0) break;  // blank line ends headers
    if (strncasecmp(h, "Content-Length:", 15) == 0) {
      contentLen = atoi(h + 15);
      if (contentLen < 0) contentLen = 0;
      if (contentLen > 512) contentLen = 512;  // clamp for safety
    }
  }

  // Read body if POST
  char body[513]{ 0 };
  if (contentLen > 0) {
    int got = c.readBytes(body, contentLen);
    body[min(got, 512)] = 0;
  }

  // ROUTES
  if (strcmp(method, "GET") == 0 && strcmp(path, "/") == 0) {
    httpSendStr(c, "text/html; charset=utf-8", String(HTML_PAGE));
    c.stop();
    return;
  }

  if (strcmp(method, "GET") == 0 && strcmp(path, "/api/state") == 0) {
    // Build JSON (RFID newest first + hist arrays)
    String json;
    json.reserve(3000);

    json += "{";
    json += "\"t\":" + String(tempC) + ",";
    json += "\"h\":" + String(humP) + ",";
    json += "\"pir\":" + String(motion ? 1 : 0) + ",";
    json += "\"gas\":" + String(gas_alarm ? 1 : 0) + ",";
    json += "\"buzz\":" + String(buzzer_on ? 1 : 0) + ",";
    json += "\"rain\":" + String(rainWet ? 1 : 0) + ",";
    json += "\"rainRaw\":" + String(rainRaw) + ",";
    json += "\"door\":" + String(door_open ? 1 : 0) + ",";
    json += "\"win\":" + String(win_open ? 1 : 0) + ",";
    json += "\"fan\":" + String(fan_mode) + ",";
    json += "\"light\":" + String(light_idx) + ",";
    json += "\"window_auto\":" + String(window_auto) + ",";

    // histT
    json += "\"histT\":[";
    for (int i = 0; i < HIST_N; i++) {
      int idx = (histHead + i) % HIST_N;
      if (i) json += ",";
      json += String(histT[idx]);
    }
    json += "],";

    // histH
    json += "\"histH\":[";
    for (int i = 0; i < HIST_N; i++) {
      int idx = (histHead + i) % HIST_N;
      if (i) json += ",";
      json += String(histH[idx]);
    }
    json += "],";

    // histR
    json += "\"histR\":[";
    for (int i = 0; i < HIST_N; i++) {
      int idx = (histHead + i) % HIST_N;
      if (i) json += ",";
      json += String(histR[idx]);
    }
    json += "],";

    // RFID log newest first
    json += "\"rfid\":[";
    for (int i = 0; i < rlogCount; i++) {
      int idx = (int)rlogHead - 1 - i;
      while (idx < 0) idx += RFID_LOG_N;
      auto& e = rlog[idx];

      if (i) json += ",";
      json += "{\"uid\":\"";
      json += e.uid;
      json += "\",\"ok\":";
      json += (e.ok ? 1 : 0);
      json += ",\"ts\":\"";
      json += fmtUptime(e.ts);
      json += "\"}";
    }
    json += "]";

    json += "}";
    httpSendStr(c, "application/json; charset=utf-8", json);
    c.stop();
    return;
  }

  if (strcmp(method, "POST") == 0 && strcmp(path, "/api/door") == 0) {
    int v = kvGetInt(body, "v", 0);
    int ms = kvGetInt(body, "ms", 0);
    if (v == 1) {
      uint32_t dur = (ms > 0) ? (uint32_t)ms : Devices::DOOR_AUTO_MS;
      doorOpenFor(dur);
    } else {
      doorCloseNow();
    }
    httpSend(c, "application/json", "{\"ok\":1}");
    c.stop();
    return;
  }

  if (strcmp(method, "POST") == 0 && strcmp(path, "/api/window") == 0) {
    int v = kvGetInt(body, "v", 0);

    window_auto = false;  // 👈 THIS IS THE KEY LINE

    if (v == 1) windowOpenNow();
    else windowCloseNow();

    httpSend(c, "application/json", "{\"ok\":1}");
    c.stop();
    return;
  }


  if (strcmp(method, "POST") == 0 && strcmp(path, "/api/window/auto") == 0) {
    window_auto = true;
    httpSend(c, "application/json", "{\"ok\":1}");
    c.stop();
    return;
  }


  if (strcmp(method, "POST") == 0 && strcmp(path, "/api/fan") == 0) {
    int v = kvGetInt(body, "v", (int)fan_mode);
    fan_mode = (uint8_t)constrain(v, 0, 3);
    fanApply();
    httpSend(c, "application/json", "{\"ok\":1}");
    c.stop();
    return;
  }

  if (strcmp(method, "POST") == 0 && strcmp(path, "/api/lights") == 0) {
    int v = kvGetInt(body, "v", (int)light_idx);
    if (v < 0) v = 0;
    light_idx = (uint8_t)(v % LED_COLOR_COUNT);
    ledApply();
    httpSend(c, "application/json", "{\"ok\":1}");
    c.stop();
    return;
  }

  if (strcmp(method, "POST") == 0 && strcmp(path, "/api/lcd") == 0) {
    char enc[220]{ 0 };
    kvGetStr(body, "text", enc, sizeof(enc));

    // decode percent-encoding using urlDecode() (returns String)
    String decoded = urlDecode(String(enc));
    decoded.trim();

    memset(lcd_custom, 0, sizeof(lcd_custom));
    decoded.toCharArray(lcd_custom, sizeof(lcd_custom));

    httpSend(c, "application/json", "{\"ok\":1}");
    c.stop();
    return;
  }

  if (strcmp(method, "POST") == 0 && strcmp(path, "/api/lcd/clear") == 0) {
    lcd_custom[0] = 0;
    httpSend(c, "application/json", "{\"ok\":1}");
    c.stop();
    return;
  }

  // fallback
  c.print("HTTP/1.1 404 Not Found\r\nConnection: close\r\n\r\n");
  c.stop();
}

/* =====================================================
   Program::begin / loop
   ===================================================== */
void Program::begin() {
  Serial.begin(115200);
  delay(200);

  Wire.begin();

  // Pins
  pinMode(Devices::BTN_LED, INPUT_PULLUP);
  pinMode(Devices::BTN_FAN, INPUT_PULLUP);

  pinMode(Devices::FAN_EN, OUTPUT);
  pinMode(Devices::FAN_PWM, OUTPUT);

  pinMode(Devices::PIR_PIN, INPUT);
  pinMode(Devices::PIR_LED, OUTPUT);

  pinMode(Devices::GAS_PIN, INPUT);
  pinMode(Devices::RAIN_PIN, INPUT);

  // Servos
  doorServo.attach(Devices::SERVO_DOOR);
  windowServo.attach(Devices::SERVO_WINDOW);
  doorCloseNow();
  windowOpenNow();

  // Fan PWM (ESP32 core 3.x)
  ledcAttach(Devices::FAN_PWM, 25000, 8);
  fanApply();

  // NeoPixel
  strip.begin();
  strip.setBrightness(60);
  strip.show();
  ledApply();

  // LCD
  lcd.init();
  lcd.backlight();
  lcdWrite2("ESP32 CASA", "Starting...");

  // RFID (I2C)
  rfid.PCD_Init();

  // Buzzer
  buzzer.setTimbre(30);
  buzzer.playTone(0, 0);

  // WiFi AP
  WiFi.mode(WIFI_AP);
  WiFi.softAP(Devices::SSID, Devices::PASS);
  server.begin();

  lcdWrite2("Connect to WiFi", "ESP32-CASA");
}

void Program::loop() {
  // Keep loop light + predictable
  sensorsTask();
  rainTask();
  gasBuzzerTask();
  rfidTask();
  doorAutoCloseTask();

  // Buttons: instant actions
  if (edgePress(Devices::BTN_LED)) {
    light_idx = (light_idx + 1) % LED_COLOR_COUNT;
    ledApply();
  }
  if (edgePress(Devices::BTN_FAN)) {
    fan_mode = (fan_mode + 1) % 4;
    fanApply();
  }

  lcdTask();
  httpTask();
}

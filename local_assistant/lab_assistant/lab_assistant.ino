// Drishti Lab Assistant (local server version)
// ESP32 + INMP441 mic + MAX98357A amp + SSD1306 OLED + push button.
// Arduino ESP32 core 3.x. Libraries: Adafruit SSD1306, Adafruit GFX, WiFiManager.
// Pins match the existing Drishti Lab Assistant wiring (see README section 2).
#include <WiFi.h>
#include <WiFiUdp.h>
#include <WiFiManager.h>
#include <Preferences.h>
#include <Wire.h>
#include <Adafruit_SSD1306.h>
#include <ESP_I2S.h>

// ---- edit these ----
// Leave empty: WiFi is configured on the device via the setup portal
// (AP "Drishti-Setup", phone browser -> 192.168.4.1) and stored in NVS.
const char* WIFI_SSID = "";
const char* WIFI_PASS = "";
const uint16_t PORT = 5000;
const uint16_t DISCOVERY_PORT = 5001;   // UDP port server.py answers discovery on
const float SPK_GAIN = 1.0f;   // software volume: 1.0 = normal, try up to 1.5 for louder
const unsigned long REC_MAX_MS = 15000;
// -------------------

#define OLED_SDA  4
#define OLED_SCL  15
#define OLED_ROT  0      // 0 = normal, 2 = 180 deg

#define MIC_WS    25
#define MIC_SCK   26
#define MIC_SD    32

#define SPK_BCLK  14
#define SPK_LRC   27
#define SPK_DIN   33

#define BUTTON_PIN  19   // external wake button to GND
#define BUTTON2_PIN 0    // onboard BOOT button

Adafruit_SSD1306 oled(128, 64, &Wire, -1);
I2SClass mic, spk;
Preferences prefs;
WiFiManager wm;
IPAddress serverIP(0, 0, 0, 0);
bool oledOk = false;
bool spkReady = false;
int micCh = 0;   // 0 = left slot, 1 = right slot (auto-detected)

void drawHeader() {
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  const char* title = "DRISHTI";
  oled.setCursor((128 - 7 * 6) / 2, 0);
  oled.print(title);
  oled.drawFastHLine(0, 10, 128, SSD1306_WHITE);
}

void showState(const char* big, const char* small = nullptr) {
  Serial.println(big);
  if (!oledOk) return;
  drawHeader();
  int w = strlen(big) * 12;
  if (w <= 120) {
    oled.setTextSize(2);
    oled.setCursor((128 - w) / 2, 22);
    oled.print(big);
  } else {
    w = strlen(big) * 6;
    oled.setTextSize(1);
    oled.setCursor((128 - w) / 2, 26);
    oled.print(big);
  }
  if (small) {
    oled.setTextSize(1);
    int sw = strlen(small) * 6;
    oled.setCursor((128 - sw) / 2, 50);
    oled.print(small);
  }
  oled.display();
}

void showCaption(const String& s) {
  Serial.println(s);
  if (!oledOk) return;
  drawHeader();
  oled.setTextSize(1);
  String lines[5];
  int n = 0;
  int i = 0, len = s.length();
  while (i < len && n < 5) {
    while (i < len && s[i] == ' ') i++;
    int j = i;
    while (j < len && j - i < 20) j++;
    if (j < len) {
      int k = j;
      while (k > i && s[k] != ' ') k--;
      if (k > i) j = k;
    }
    String part = s.substring(i, j);
    part.trim();
    if (part.length()) lines[n++] = part;
    i = j;
  }
  int totalH = n * 10;
  int y = 14 + (50 - totalH) / 2;
  for (int t = 0; t < n; t++) {
    int w = lines[t].length() * 6;
    oled.setCursor((128 - w) / 2, y);
    oled.print(lines[t]);
    y += 10;
  }
  oled.display();
}

void showListening(float frac) {
  if (!oledOk) return;
  drawHeader();
  oled.setTextSize(1);
  const char* msg = "Listening";
  oled.setCursor((128 - strlen(msg) * 6) / 2, 15);
  oled.print(msg);
  int x = 10, y = 30, w = 108, h = 12;
  oled.drawRect(x, y, w, h, SSD1306_WHITE);
  int fill = (int)(frac * (w - 4));
  if (fill > 0) oled.fillRect(x + 2, y + 2, fill, h - 4, SSD1306_WHITE);
  const char* sub = "Release to send";
  oled.setCursor((128 - strlen(sub) * 6) / 2, 52);
  oled.print(sub);
  oled.display();
}

void fail(const char* s) {
  showState(s);
  while (true) delay(1000);
}

bool buttonDown() {
  return digitalRead(BUTTON_PIN) == LOW || digitalRead(BUTTON2_PIN) == LOW;
}

// INMP441 sends data only on the slot selected by its L/R pin; the other
// slot reads as 0. Pick the slot that actually carries data.
void detectMic() {
  static int32_t raw[1024];
  unsigned long t = millis();
  double sumL = 0, sumR = 0;
  long cnt = 0;
  while (millis() - t < 500) {
    size_t bytes = mic.readBytes((char*)raw, sizeof(raw));
    size_t n = bytes / 4;
    for (size_t i = 0; i + 1 < n; i += 2) {
      int32_t l = raw[i] >> 14, r = raw[i + 1] >> 14;
      sumL += (double)l * l;
      sumR += (double)r * r;
      cnt++;
    }
  }
  if (cnt > 0) {
    double rmsL = sqrt(sumL / cnt), rmsR = sqrt(sumR / cnt);
    micCh = (rmsR > rmsL) ? 1 : 0;
    Serial.printf("Mic L rms=%.0f R rms=%.0f -> %s slot\n", rmsL, rmsR, micCh ? "RIGHT" : "LEFT");
  }
}

bool spkStart() {
  if (spkReady) return true;
  spk.setPins(SPK_BCLK, SPK_LRC, SPK_DIN);
  if (!spk.begin(I2S_MODE_STD, 16000, I2S_DATA_BIT_WIDTH_16BIT,
                 I2S_SLOT_MODE_STEREO)) return false;
  spkReady = true;
  static int16_t zeros[1600];   // 50 ms silence so DMA starts clean
  spk.write((uint8_t*)zeros, sizeof(zeros));
  return true;
}

void spkStop() {
  if (!spkReady) return;
  static int16_t zeros[6400];   // 100 ms silence flush, then shut TX down
  spk.write((uint8_t*)zeros, sizeof(zeros));
  delay(150);
  spk.end();
  spkReady = false;
}

void spkKill() {
  if (!spkReady) return;
  spk.end();
  spkReady = false;
}

bool connectWith(const char* ssid, const char* pass, unsigned long ms) {
  if (!ssid || !*ssid) return false;
  showState("WiFi...", "Connecting");
  WiFi.begin(ssid, pass);
  unsigned long t = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t < ms) delay(200);
  return WiFi.status() == WL_CONNECTED;
}

// Connects with WiFi saved from the setup portal (NVS), else the firmware
// default. If both fail, opens a phone setup portal (AP "Drishti-Setup").
bool ensureWiFi() {
  if (WiFi.status() == WL_CONNECTED) return true;
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);
  if (connectWith(wm.getWiFiSSID().c_str(), wm.getWiFiPass().c_str(), 12000) ||
      connectWith(WIFI_SSID, WIFI_PASS, 12000)) {
    Serial.println("WiFi OK, IP: " + WiFi.localIP().toString());
    return true;
  }
  Serial.println("Starting setup portal AP: Drishti-Setup");
  showState("WiFi setup", "AP: Drishti-Setup");
  wm.setDebugOutput(false);
  wm.setConfigPortalTimeout(0);
  wm.startConfigPortal("Drishti-Setup");
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("WiFi OK (portal), IP: " + WiFi.localIP().toString());
    return true;
  }
  return false;
}

bool discoverServer(IPAddress& out) {
  WiFiUDP udp;
  if (!udp.begin(DISCOVERY_PORT)) return false;
  for (int attempt = 0; attempt < 4; attempt++) {
    udp.beginPacket(IPAddress(255, 255, 255, 255), DISCOVERY_PORT);
    udp.write((const uint8_t*)"DRISHTI?", 8);
    udp.endPacket();
    unsigned long t = millis();
    while (millis() - t < 500) {
      if (udp.parsePacket() > 0) {
        char buf[64];
        int n = udp.read(buf, sizeof(buf) - 1);
        if (n > 0) {
          buf[n] = 0;
          if (strncmp(buf, "DRISHTI ", 8) == 0) {
            IPAddress ip;
            if (ip.fromString(buf + 8)) {
              out = ip;
              udp.stop();
              return true;
            }
          }
        }
      }
      delay(10);
    }
  }
  udp.stop();
  return false;
}

bool resolveServer() {
  showState("Finding...", "Searching laptop");
  IPAddress found;
  if (discoverServer(found)) {
    serverIP = found;
    prefs.putString("server_ip", found.toString());
    Serial.println("Server found: " + found.toString());
    return true;
  }
  Serial.println("Server not found");
  return false;
}

void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(BUTTON2_PIN, INPUT_PULLUP);

  Wire.begin(OLED_SDA, OLED_SCL);
  oledOk = oled.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  if (!oledOk) Serial.println("OLED not found");
  oled.setRotation(OLED_ROT);

  mic.setPins(MIC_SCK, MIC_WS, -1, MIC_SD);
  if (!mic.begin(I2S_MODE_STD, 16000, I2S_DATA_BIT_WIDTH_32BIT,
                 I2S_SLOT_MODE_STEREO)) fail("Mic error");
  detectMic();

  prefs.begin("drishti", false);

  ensureWiFi();
  String saved = prefs.getString("server_ip", "");
  if (saved.length() && serverIP.fromString(saved)) {
    Serial.println("Saved server IP: " + saved);
  }
  if (serverIP == IPAddress(0, 0, 0, 0)) resolveServer();
  showState("Ready", "Hold button + speak");
}

void talk() {
  if (!ensureWiFi()) {
    showState("No WiFi", "Try again");
    return;
  }
  WiFiClient client;
  if (!client.connect(serverIP, PORT, 5000)) {
    client.stop();
    if (!resolveServer() || !client.connect(serverIP, PORT, 5000)) {
      client.stop();
      showState("No server", "Check laptop + firewall");
      return;
    }
  }
  client.setNoDelay(true);
  Serial.println("Listening");
  showListening(0);

  static int32_t raw[1024];
  static int16_t pcm[512];
  unsigned long start = millis();
  unsigned long lastLoud = start;
  unsigned long lastBar = 0;
  double peakRms = 0;

  // record while the button is held (max 15 s); stop early after 1.5 s of silence
  while (buttonDown() && millis() - start < REC_MAX_MS && client.connected()) {
    size_t bytes = mic.readBytes((char*)raw, sizeof(raw));
    size_t n = (bytes / 4) / 2;   // stereo frames
    if (n == 0) continue;
    double sum = 0;
    for (size_t i = 0; i < n; i++) {
      int16_t s = (int16_t)constrain(raw[2 * i + micCh] >> 14, -32768, 32767);
      pcm[i] = s;
      sum += (double)s * s;
    }
    double rms = sqrt(sum / n);
    unsigned long now = millis();
    if (rms > peakRms) peakRms = rms;
    if (now - start < 1200 || rms > peakRms * 0.45) lastLoud = now;

    uint16_t len = n * 2;
    client.write((uint8_t*)&len, 2);
    client.write((uint8_t*)pcm, len);

    if (now - lastBar > 90) {
      lastBar = now;
      float frac = (float)(rms / 30000.0);
      if (frac > 1.0f) frac = 1.0f;
      showListening(frac);
    }
    if (now - start > 1500 && now - lastLoud > 1500) {
      Serial.println("Silence - stop recording");
      break;
    }
  }
  uint16_t end = 0;
  client.write((uint8_t*)&end, 2);
  Serial.printf("Sent end after %lu ms\n", millis() - start);

  showState("Thinking", "Wait...");
  unsigned long wait = millis();
  while (!client.available()) {
    if (buttonDown()) {               // press again to cancel while waiting
      client.stop();
      Serial.println("Cancelled wait");
      showState("Ready", "Hold button + speak");
      return;
    }
    if (!client.connected() || millis() - wait > 45000) {
      Serial.println("Server timeout");
      showState("No response", "Server timeout");
      client.stop();
      return;
    }
    delay(10);
  }
  Serial.printf("Response after %lu ms\n", millis() - wait);

  client.setTimeout(30000);
  String heard = client.readStringUntil('\n');
  if (heard.length() && heard != "-") {
    Serial.println("Heard: " + heard);
    showCaption("Heard: " + heard);
  }
  String caption = client.readStringUntil('\n');
  uint32_t total = 0;
  if (client.readBytes((uint8_t*)&total, 4) != 4) {
    Serial.println("Header read failed");
    showState("Reply error", "Try again");
    client.stop();
    return;
  }
  Serial.printf("Caption: %s | audio bytes: %u\n", caption.c_str(), (unsigned)total);
  showCaption(caption);

  if (!spkStart()) {
    Serial.println("spkStart failed");
    showState("Spk error", "Check amp wiring");
    client.stop();
    return;
  }
  Serial.println("Playback start");
  static int16_t in[256];
  static int16_t out[512];
  bool stopped = false;
  while (total > 0) {
    if (buttonDown()) {
      stopped = true;
      break;
    }
    size_t want = min((uint32_t)sizeof(in), total);
    size_t got = client.readBytes((uint8_t*)in, want);
    if (got == 0) break;
    got &= ~(size_t)1;
    if (got == 0) break;
    for (size_t i = 0; i < got / 2; i++) {
      int32_t v = (int32_t)(in[i] * SPK_GAIN);
      int16_t s = (int16_t)constrain(v, -32768, 32767);
      out[2 * i] = out[2 * i + 1] = s;
    }
    spk.write((uint8_t*)out, got * 2);
    total -= got;
  }
  if (stopped) {
    spkKill();
    client.stop();
    Serial.println("Stopped");
    showState("Ready", "Hold button + speak");
    return;
  }
  spkStop();
  client.stop();
  Serial.println("Playback done");
  // keep the caption on screen for a bit
  unsigned long hold = millis();
  while (millis() - hold < 2500 && !buttonDown()) delay(20);
  showState("Ready", "Hold button + speak");
}

void loop() {
  if (buttonDown()) {
    delay(30);  // debounce
    if (buttonDown()) {
      talk();
      while (buttonDown()) delay(10);
    }
  }
}

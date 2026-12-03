/**************************************************************************
  Now Spinning — a record-player concert notifier
  LILYGO T-Display (ESP32) + SG90/Miuzei MS18 servo on pin 27

    - Connects to WiFi, asks SeatGeek for the next indie/pop concerts near NYC.
    - Cozy display: spinning record graphic, artist (auto-fit), venue, date,
      countdown pill. On-screen record actually rotates.
    - Servo (the real record) sways; closer show = faster. Day of = "TONIGHT".
    - LEFT (GPIO 0) = next show   RIGHT (GPIO 35) = surprise me
    - Falls back to baked-in shows if WiFi/API fails.

  NOTE: use a phone hotspot (Maximize Compatibility ON) — campus WiFi won't work.
**************************************************************************/

#include "TFT_eSPI.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>   // Benoit Blanchon's library (v7) - install via Library Manager
#include <ESP32Servo.h>
#include <time.h>
#include <math.h>

// ------------------- THINGS YOU EDIT -------------------
const char* ssid     = "iPhone";
const char* password = "ceyda2024";

const char* SG_CLIENT_ID = "NjM4NjY0ODN8MTc5NjA5MzgxMS4wNTc4MDM5";
const char* CITY         = "New York";

// -------------------- PINS / SERVO ---------------------
#define PIN_SG90      27
#define BUTTON_LEFT   0
#define BUTTON_RIGHT  35
#define PWM_FREQ_HZ   50
#define PULSE_MIN_US  500
#define PULSE_MAX_US  2400

Servo servo;
TFT_eSPI tft = TFT_eSPI();
TFT_eSprite spr = TFT_eSprite(&tft);

// cozy palette (set in setup)
uint16_t C_BG, C_CREAM, C_GOLD, C_ORANGE, C_VINYL, C_LABEL, C_GROOVE, C_DIM, C_PILL, C_NOTCH;

// per-show accent colors (cozy / bedroom-pop); each show uses the next one
const int NACC = 8;
const uint8_t accR[NACC] = {234, 221, 226, 150, 176, 210,  96, 236};
const uint8_t accG[NACC] = {150, 128, 182, 182, 152, 120, 172, 138};
const uint8_t accB[NACC] = { 70, 138,  96, 140, 212,  92, 168, 112};
uint16_t ACC[NACC], ACC_DIM[NACC];

volatile bool leftButtonPressed  = false;
volatile bool rightButtonPressed = false;
volatile unsigned long lastLeftMs = 0, lastRightMs = 0;

// forward declarations (IRAM_ATTR confuses the IDE's auto-prototype step)
void IRAM_ATTR pressedLeftButton();
void IRAM_ATTR pressedRightButton();

// ----------------- SHOW DATA ---------------------------
const int MAX_SHOWS = 8;
String showName[MAX_SHOWS];
String showVenue[MAX_SHOWS];
String showDate[MAX_SHOWS];
int    showCount = 0;
int    idx = 0;

// ----------------- SERVO + ANIMATION -------------------
int   swayAngle = 90, swayDir = 1;
const int SWAY_MIN = 15, SWAY_MAX = 165;   // big dramatic swing (nearly the servo's full range)
unsigned long lastStepMs = 0, lastFrameMs = 0;
float recAngle = 0;                         // on-screen record spin

// =======================================================
void setup() {
  Serial.begin(115200);

  tft.init();
  tft.setRotation(1);
  C_BG     = tft.color565(26, 22, 20);
  C_CREAM  = tft.color565(244, 232, 208);
  C_GOLD   = tft.color565(214, 170, 108);
  C_ORANGE = tft.color565(234, 150, 70);
  C_VINYL  = tft.color565(20, 19, 18);
  C_LABEL  = tft.color565(214, 120, 58);
  C_GROOVE = tft.color565(52, 48, 44);
  C_DIM    = tft.color565(150, 140, 126);
  C_PILL   = tft.color565(52, 42, 38);
  C_NOTCH  = tft.color565(150, 85, 45);
  for (int i = 0; i < NACC; i++) {
    ACC[i]     = tft.color565(accR[i], accG[i], accB[i]);
    ACC_DIM[i] = tft.color565((uint8_t)(accR[i]*0.42), (uint8_t)(accG[i]*0.42), (uint8_t)(accB[i]*0.42));
  }
  tft.fillScreen(C_BG);
  spr.createSprite(tft.width(), tft.height());

  ESP32PWM::allocateTimer(0);
  servo.setPeriodHertz(PWM_FREQ_HZ);
  servo.attach(PIN_SG90, PULSE_MIN_US, PULSE_MAX_US);
  servo.write(90);

  pinMode(BUTTON_LEFT, INPUT_PULLUP);
  pinMode(BUTTON_RIGHT, INPUT);   // GPIO35 is input-only, no internal pull-up; T-Display has an external one
  attachInterrupt(digitalPinToInterrupt(BUTTON_LEFT),  pressedLeftButton,  FALLING);
  attachInterrupt(digitalPinToInterrupt(BUTTON_RIGHT), pressedRightButton, FALLING);

  message("Connecting to WiFi...");
  WiFi.begin(ssid, password);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) { delay(500); Serial.print("."); }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi connected: " + WiFi.localIP().toString());
    configTzTime("EST5EDT,M3.2.0,M11.1.0", "pool.ntp.org", "time.nist.gov");
    delay(1500);
    message("Finding shows...");
    fetchShows();
  } else {
    Serial.println("\nNo WiFi - using fallback shows");
    loadFallback();
  }
}

// =======================================================
void loop() {
  if (leftButtonPressed)  { leftButtonPressed  = false; if (showCount) { idx = (idx + 1) % showCount; quickSpin(); } }
  if (rightButtonPressed) {
    rightButtonPressed = false;
    if (showCount > 1) { int n; do { n = random(showCount); } while (n == idx); idx = n; quickSpin(); }
    else if (showCount) { quickSpin(); }
  }

  // servo sway
  int stepDelay = swaySpeed();
  if (millis() - lastStepMs >= (unsigned long)stepDelay) {
    lastStepMs = millis();
    swayAngle += swayDir;
    if (swayAngle >= SWAY_MAX || swayAngle <= SWAY_MIN) swayDir = -swayDir;
    servo.write(swayAngle);
  }

  // animate the screen ~17 fps (spins the on-screen record)
  if (millis() - lastFrameMs >= 58) {
    lastFrameMs = millis();
    recAngle += 0.22;
    render();
  }
}

bool clockReady() { return time(nullptr) > 1735689600; }

int swaySpeed() {
  if (showCount == 0 || !clockReady()) return 30;
  long d = daysUntil(showDate[0]);
  if (d <= 0) return 6;
  return constrain(8 + (int)d * 4, 8, 130);
}

void quickSpin() {
  for (int i = 0; i < 2; i++) {
    for (int a = 60; a <= 120; a += 6) { servo.write(a); delay(6); }
    for (int a = 120; a >= 60; a -= 6) { servo.write(a); delay(6); }
  }
  servo.write(swayAngle);
}

// =======================================================
void fetchShows() {
  WiFiClientSecure client; client.setInsecure();
  HTTPClient http;

  String url = "https://api.seatgeek.com/2/events";
  url += "?type=concert";
  url += "&venue.city=" + urlEncode(CITY);
  url += "&datetime_utc.gte=" + todayDate();
  url += "&sort=datetime_utc.asc";
  url += "&per_page=10";  // pull extra so there's enough left after de-duping artists
  url += "&client_id=" + String(SG_CLIENT_ID);

  Serial.println("GET " + url);
  http.begin(client, url);
  int code = http.GET();
  Serial.printf("HTTP code: %d\n", code);
  if (code != 200) { Serial.println("-> non-200, using fallback"); http.end(); loadFallback(); return; }

  // Let HTTPClient de-chunk the response into a String (this is what worked at
  // per_page=3). Then parse with a FILTER so only the 4 fields we draw survive -
  // the parsed document stays a few KB no matter how big the raw body is.
  String body = http.getString();
  http.end();
  Serial.printf("body: %d bytes | free heap: %d\n", body.length(), ESP.getFreeHeap());

  JsonDocument filter;
  filter["events"][0]["short_title"]    = true;
  filter["events"][0]["title"]          = true;
  filter["events"][0]["datetime_local"] = true;
  filter["events"][0]["venue"]["name"]  = true;

  JsonDocument doc;
  DeserializationError err = deserializeJson(
      doc, body, DeserializationOption::Filter(filter));
  if (err) { Serial.print("-> parse failed: "); Serial.println(err.c_str()); loadFallback(); return; }

  JsonArray events = doc["events"].as<JsonArray>();
  Serial.printf("events in response: %d\n", events.size());
  showCount = 0;
  for (JsonObject e : events) {
    if (showCount >= MAX_SHOWS) break;
    const char* nm = e["short_title"] | "";
    if (strlen(nm) == 0) nm = e["title"] | "Unknown";
    String name = String(nm);

    // skip repeat artists (a residency lists the same act on many nights)
    bool dup = false;
    for (int j = 0; j < showCount; j++)
      if (showName[j].equalsIgnoreCase(name)) { dup = true; break; }
    if (dup) { Serial.printf("skip dup: %s\n", name.c_str()); continue; }

    const char* dt    = e["datetime_local"] | "";
    const char* venue = e["venue"]["name"]  | "Venue TBA";
    showName[showCount]  = name;
    showVenue[showCount] = String(venue);
    showDate[showCount]  = String(dt).substring(0, 10);
    Serial.printf("show %d: %s @ %s (%s)\n", showCount,
                  showName[showCount].c_str(), showVenue[showCount].c_str(),
                  showDate[showCount].c_str());
    showCount++;
  }
  if (showCount == 0) loadFallback();
  idx = 0;
}

void loadFallback() {
  Serial.println("Using fallback shows");
  showName[0] = "Clairo";      showVenue[0] = "Brooklyn Steel";        showDate[0] = "2026-12-05";
  showName[1] = "beabadoobee"; showVenue[1] = "Terminal 5";            showDate[1] = "2026-12-12";
  showName[2] = "The 1975";    showVenue[2] = "Madison Square Garden"; showDate[2] = "2026-12-20";
  showCount = 3; idx = 0;
}

// =======================================================
// COZY DISPLAY
// cozy dark background with a gentle wash of the current show's color
void drawBgGradient(int ai) {
  int w = tft.width(), h = tft.height();
  float br = accR[ai] * 0.26f, bg = accG[ai] * 0.22f, bb = accB[ai] * 0.26f;
  const float tr = 22, tg = 18, tb = 17;        // warm near-black at the top
  for (int y = 0; y < h; y++) {
    float t = (float)y / (h - 1);
    uint8_t r = (uint8_t)(tr + (br - tr) * t);
    uint8_t g = (uint8_t)(tg + (bg - tg) * t);
    uint8_t b = (uint8_t)(tb + (bb - tb) * t);
    spr.drawFastHLine(0, y, w, tft.color565(r, g, b));
  }
}

void render() {
  int w = tft.width(), h = tft.height();
  int ai = (showCount ? idx : 0) % NACC;
  uint16_t acc = ACC[ai];

  drawBgGradient(ai);

  // ---- spinning record on the right ----
  int cx = w - 48, cy = h / 2 + 4, R = 45;
  spr.fillCircle(cx, cy, R + 3, acc);             // colored platter ring (per show)
  spr.fillCircle(cx, cy, R, C_VINYL);
  for (int g = R - 6; g > 17; g -= 6) spr.drawCircle(cx, cy, g, C_GROOVE);
  spr.fillCircle(cx, cy, 15, acc);                // label in this show's color
  // rotating notch so it looks like it's spinning
  int nx = cx + (int)(cos(recAngle) * 12);
  int ny = cy + (int)(sin(recAngle) * 12);
  spr.drawLine(cx, cy, nx, ny, C_VINYL);
  spr.fillCircle(cx, cy, 3, C_VINYL);             // center hole
  // little tonearm
  spr.drawLine(w - 5, 9, cx + 9, cy - 9, C_DIM);
  spr.fillRect(cx + 5, cy - 13, 7, 5, C_DIM);

  if (showCount == 0) {
    spr.setTextColor(C_CREAM);
    spr.setTextDatum(TL_DATUM);
    spr.drawString("Now Spinning", 10, 16, 4);
    spr.pushSprite(0, 0);
    return;
  }

  int maxW = cx - R - 16;            // text room before the record
  spr.setTextDatum(TL_DATUM);

  // header (this show's color)
  spr.setTextColor(acc);
  spr.drawString("NOW PLAYING", 10, 8, 2);

  // artist name, auto-fit (transparent so the gradient shows through)
  spr.setTextColor(C_CREAM);
  if (spr.textWidth(showName[idx], 4) <= maxW) {
    spr.drawString(showName[idx], 10, 26, 4);
  } else if (spr.textWidth(showName[idx], 2) <= maxW) {
    spr.drawString(showName[idx], 10, 30, 2);     // smaller font
  } else {
    spr.drawString(clip(showName[idx], maxW, 2), 10, 30, 2);  // trim + ".."
  }

  // venue
  spr.setTextColor(C_GOLD);
  spr.drawString(clip(showVenue[idx], maxW, 2), 10, 60, 2);

  // date
  spr.setTextColor(C_DIM);
  spr.drawString(prettyDate(showDate[idx]), 10, 80, 2);

  // countdown pill
  bool ready = clockReady();
  long d = ready ? daysUntil(showDate[idx]) : 1;
  int py = 102, ph = 22;
  spr.setTextDatum(ML_DATUM);
  if (ready && d <= 0) {
    spr.fillRoundRect(10, py, 92, ph, 7, acc);
    spr.setTextColor(C_BG);
    spr.drawString("TONIGHT", 22, py + ph / 2, 2);
  } else if (ready) {
    String cd = (d == 1) ? "in 1 day" : "in " + String(d) + " days";
    int pw = 28 + cd.length() * 9;
    spr.fillRoundRect(10, py, pw, ph, 7, ACC_DIM[ai]);
    spr.setTextColor(C_CREAM);
    spr.drawString(cd, 22, py + ph / 2, 2);
  } else {
    spr.setTextColor(C_DIM);
    spr.drawString("upcoming", 10, py + ph / 2, 2);
  }
  spr.setTextDatum(TL_DATUM);

  // position dots (active = this show's color)
  for (int i = 0; i < showCount; i++)
    spr.fillCircle(14 + i * 10, h - 6, 2, (i == idx) ? acc : C_GROOVE);

  spr.pushSprite(0, 0);
}

void message(const char* msg) {
  spr.fillSprite(C_BG);
  spr.setTextColor(C_CREAM, C_BG);
  spr.setTextDatum(TL_DATUM);
  spr.drawString(msg, 12, 22, 2);
  spr.pushSprite(0, 0);
}

// =======================================================
void IRAM_ATTR pressedLeftButton()  { unsigned long t = millis(); if (t - lastLeftMs  > 250) { leftButtonPressed  = true; lastLeftMs  = t; } }
void IRAM_ATTR pressedRightButton() { unsigned long t = millis(); if (t - lastRightMs > 250) { rightButtonPressed = true; lastRightMs = t; } }

// trim a string with ".." until it fits maxW at the given font
String clip(String s, int maxW, int font) {
  if (spr.textWidth(s, font) <= maxW) return s;
  while (s.length() > 1 && spr.textWidth(s + "..", font) > maxW) s.remove(s.length() - 1);
  return s + "..";
}

String todayDate() {
  time_t now = time(nullptr); struct tm t; localtime_r(&now, &t);
  char buf[11]; strftime(buf, sizeof(buf), "%Y-%m-%d", &t); return String(buf);
}

String prettyDate(String ymd) {
  const char* m[] = {"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
  int mon = ymd.substring(5, 7).toInt();
  int day = ymd.substring(8, 10).toInt();
  if (mon < 1 || mon > 12) return ymd;
  return String(m[mon - 1]) + " " + String(day);
}

long daysUntil(String ymd) {
  struct tm show = {0};
  show.tm_year = ymd.substring(0, 4).toInt() - 1900;
  show.tm_mon  = ymd.substring(5, 7).toInt() - 1;
  show.tm_mday = ymd.substring(8, 10).toInt();
  show.tm_hour = 12;
  time_t showT = mktime(&show);
  time_t now = time(nullptr);
  struct tm nt; localtime_r(&now, &nt);
  nt.tm_hour = 12; nt.tm_min = 0; nt.tm_sec = 0;
  return (long) round(difftime(showT, mktime(&nt)) / 86400.0);
}

String urlEncode(String s) {
  String out = "";
  for (unsigned int i = 0; i < s.length(); i++) { char c = s[i]; out += (c == ' ') ? "%20" : String(c); }
  return out;
}
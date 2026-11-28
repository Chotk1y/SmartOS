/*
  SmartOS — ESP32 CYD 2.4" (ESP32-2432S028R)
  Apple-smooth touch UI · BLE (iOS/CoreBluetooth) · WiFi+NTP · Music
*/

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <SPI.h>
#include <Wire.h>
#include <XPT2046_Touchscreen.h>
#include <WiFi.h>
#include <time.h>
#include <Preferences.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include "ble_protocol.h"

#ifndef WIFI_SSID_DEFAULT
#define WIFI_SSID_DEFAULT ""
#endif
#ifndef WIFI_PASS_DEFAULT
#define WIFI_PASS_DEFAULT ""
#endif

#define T_CLK 25
#define T_MOSI 32
#define T_MISO 39
#define T_CS 33
#define T_IRQ 36
#define AUDIO_PIN 26
#define AUDIO_CH 0
#define LED_R 17
#define LED_G 16
#define LED_B 4
#define LCD_BL 21

#define W 320
#define H 240
#define SB 22

#define TOUCH_DEBUG false
#define CAL_X_MIN 200
#define CAL_X_MAX 3700
#define CAL_Y_MIN 240
#define CAL_Y_MAX 3800
#define TOUCH_Z_MIN 200
#define TX_DEBOUNCE 180

TFT_eSPI tft;
SPIClass tsSPI(HSPI);
XPT2046_Touchscreen tsHspi(T_CS);      // separate HSPI bus (classic CYD)
enum TouchBus { TB_TFT, TB_HSPI, TB_NONE };
TouchBus touchBus = TB_NONE;
Preferences prefs;

struct TouchPoint { int16_t x, y, z; };

void i2cScanPins(int sda, int scl) {
  Wire.end();
  delay(5);
  Wire.begin(sda, scl);
  Wire.setClock(100000);
  Serial.printf("I2C scan SDA=%d SCL=%d:", sda, scl);
  int found = 0;
  for (uint8_t a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      Serial.printf(" 0x%02X", a);
      found++;
    }
  }
  if (!found) Serial.print(" (none)");
  Serial.println();
}

void touchBegin() {
  // One I2C probe for capacitive variants (safe pins only — avoid BL/LED)
  i2cScanPins(33, 32);
  i2cScanPins(32, 33);
  Wire.end();

  // Reclaim touch GPIOs after any Wire use
  pinMode(T_CS, OUTPUT);
  digitalWrite(T_CS, HIGH);
  pinMode(T_CLK, OUTPUT);
  pinMode(T_MOSI, OUTPUT);
  pinMode(T_MISO, INPUT);
  pinMode(T_IRQ, INPUT);

  tsSPI.begin(T_CLK, T_MISO, T_MOSI, T_CS);
  tsHspi.begin(tsSPI);
  tsHspi.setRotation(1);

  TS_Point hp = tsHspi.getPoint();
  bool hspiAlive = (hp.x > 50 && hp.y > 50 && hp.x < 4000 && hp.y < 4000);
  touchBus = hspiAlive ? TB_HSPI : TB_TFT;

  Serial.printf("Touch bus=%s  HSPI x=%d y=%d z=%d  IRQ=%d\n",
                touchBus == TB_HSPI ? "HSPI" : "TFT",
                hp.x, hp.y, hp.z, digitalRead(T_IRQ));
}

bool touchRead(TouchPoint& p) {
  if (touchBus == TB_TFT) {
    uint16_t x = 0, y = 0;
    if (!tft.getTouch(&x, &y)) return false;
    p.x = (int16_t)x;
    p.y = (int16_t)y;
    p.z = 1000;
    return true;
  }
  if (!tsHspi.touched()) return false;
  TS_Point r = tsHspi.getPoint();
  if (r.z < TOUCH_Z_MIN) return false;
  if ((r.x == 0 && r.y == 0) || r.x >= 4090 || r.y >= 4090) return false;
  p.x = r.x;
  p.y = r.y;
  p.z = r.z;
  return true;
}

uint16_t cBG, cCard, cElev, cBorder, cHair;
uint16_t cBlue, cGreen, cRed, cOrange, cPurple, cTeal, cGray;
uint16_t cWhite, cBlack, cText, cSub, cDock, cFill;

enum Screen { SCR_HOME, SCR_MSGS, SCR_MUSIC, SCR_WIFI, SCR_CLOCK, SCR_SETTINGS, SCR_PHONE };
Screen curScr = SCR_HOME;
bool needsRedraw = true;
String dialBuf = "";
String nowTitle = "";
String nowArtist = "";
bool nowRemote = false;

int clkH = 12, clkM = 0, clkS = 0;
bool ntpOK = false;
unsigned long lastSecMs = 0;

bool wifiOK = false;
bool wifiScanning = false;
bool wifiJoining = false;
String wifiSSID = "";
String wifiPass = "";
unsigned long wifiJoinTimer = 0;
int netCount = 0;
struct WNet { String ssid; int32_t rssi; };
WNet nets[16];
int selNet = -1;
enum WifiSub { WS_LIST, WS_PASSWORD, WS_CONNECTING };
WifiSub wifiSub = WS_LIST;

BLEServer* bleServer = nullptr;
BLECharacteristic* bleTX = nullptr;
BLECharacteristic* bleInfo = nullptr;
bool bleConn = false;
volatile bool bleNewMsg = false;
char bleMsgBuf[256] = {0};

#define MAX_MSG 24
struct Msg { String text; bool fromPhone; uint8_t h, m; };
Msg msgs[MAX_MSG];
int msgCount = 0;

struct Notif { String title, body; uint16_t color; };
Notif notif;
bool notifVisible = false;
unsigned long notifTs = 0;

struct Note { uint16_t freq; uint16_t dur; };
const Note MARIO[] = {
  {660,100},{0,50},{660,100},{0,100},{660,100},{0,100},{523,100},{660,100},
  {0,100},{784,200},{0,300},{392,200},{0,300},{523,150},{0,150},{392,150},
  {0,150},{330,150},{0,150},{440,100},{0,50},{494,100},{0,50},{466,100},
  {0,50},{440,100},{0,100},{392,133},{660,133},{784,133},{880,100},
  {0,100},{698,100},{784,100},{0,100},{660,100},{0,100},{523,100},
  {587,100},{494,100},{0,200}
};
const Note TETRIS[] = {
  {659,400},{494,200},{523,200},{587,400},{523,200},{494,200},
  {440,400},{440,200},{523,200},{659,400},{587,200},{523,200},
  {494,500},{0,100},{523,200},{659,400},{784,400},{698,200},
  {784,200},{659,400},{523,200},{440,200},{392,400},{392,200},
  {440,200},{494,400},{587,400},{659,400},{523,400},{440,400},
  {392,600},{0,200}
};
const Note BIRTHDAY[] = {
  {264,300},{264,100},{297,400},{264,400},{352,400},{330,800},
  {264,300},{264,100},{297,400},{264,400},{396,400},{352,800},
  {264,300},{264,100},{528,400},{440,400},{352,400},{330,400},{297,800},
  {462,300},{462,100},{440,400},{352,400},{396,400},{352,800},{0,100}
};
const int MARIO_LEN = sizeof(MARIO)/sizeof(Note);
const int TETRIS_LEN = sizeof(TETRIS)/sizeof(Note);
const int BIRTHDAY_LEN = sizeof(BIRTHDAY)/sizeof(Note);

struct MusicState {
  bool playing;
  int track;
  int noteIdx;
  int progress;
  uint8_t volume;
  unsigned long noteTimer;
  unsigned long progTimer;
};
MusicState music = {false, 0, 0, 0, 160, 0, 0};
const char* SONG_NAMES[] = {"Mario Theme", "Tetris", "Happy Birthday"};
const Note* SONGS[] = {MARIO, TETRIS, BIRTHDAY};
const int SONG_LENS[] = {MARIO_LEN, TETRIS_LEN, BIRTHDAY_LEN};
const int SONG_COUNT = 3;
uint16_t SONG_COLORS[3];

int16_t txX = -1, txY = -1;
bool txTouched = false, txHandled = false;
unsigned long txTime = 0;

String kbInput = "";
bool kbShift = false;
const char* KB_LO[] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
const char* KB_HI[] = {"QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
#define KB_Y 92
#define KB_KW 28
#define KB_KH 22
#define KB_GAP 2

uint8_t brightness = 230;

void goTo(Screen s) { curScr = s; needsRedraw = true; }
void goHome() { goTo(SCR_HOME); }
void beginNtp();

void initColors() {
  cBG     = tft.color565(8, 8, 12);
  cCard   = tft.color565(28, 28, 34);
  cElev   = tft.color565(44, 44, 52);
  cBorder = tft.color565(58, 58, 68);
  cHair   = tft.color565(48, 48, 56);
  cBlue   = tft.color565(10, 132, 255);
  cGreen  = tft.color565(48, 209, 88);
  cRed    = tft.color565(255, 69, 58);
  cOrange = tft.color565(255, 159, 10);
  cPurple = tft.color565(191, 90, 242);
  cTeal   = tft.color565(100, 210, 255);
  cGray   = tft.color565(142, 142, 147);
  cWhite  = 0xFFFF;
  cBlack  = 0x0000;
  cText   = 0xFFFF;
  cSub    = tft.color565(152, 152, 157);
  cDock   = tft.color565(18, 18, 24);
  cFill   = tft.color565(22, 22, 28);
  SONG_COLORS[0] = cOrange;
  SONG_COLORS[1] = cPurple;
  SONG_COLORS[2] = cGreen;
}

String timeStr() {
  char buf[8];
  snprintf(buf, sizeof(buf), "%02d:%02d", clkH, clkM);
  return String(buf);
}

String timeStrFull() {
  char buf[12];
  snprintf(buf, sizeof(buf), "%02d:%02d:%02d", clkH, clkM, clkS);
  return String(buf);
}

void saveClockPrefs() {
  prefs.putUChar("clkH", (uint8_t)clkH);
  prefs.putUChar("clkM", (uint8_t)clkM);
  prefs.putUChar("clkS", (uint8_t)clkS);
}

void loadClockPrefs() {
  clkH = prefs.getUChar("clkH", 12);
  clkM = prefs.getUChar("clkM", 0);
  clkS = prefs.getUChar("clkS", 0);
}

void pushMsg(const String& txt, bool fromPhone) {
  if (msgCount >= MAX_MSG) {
    for (int i = 0; i < MAX_MSG - 1; i++) msgs[i] = msgs[i + 1];
    msgCount = MAX_MSG - 1;
  }
  msgs[msgCount++] = {txt, fromPhone, (uint8_t)clkH, (uint8_t)clkM};
}

void showNotif(const String& title, const String& body, uint16_t color) {
  notif = {title, body, color};
  notifVisible = true;
  notifTs = millis();
  needsRedraw = true;
}

void setLED(uint8_t r, uint8_t g, uint8_t b) {
  analogWrite(LED_R, 255 - r);
  analogWrite(LED_G, 255 - g);
  analogWrite(LED_B, 255 - b);
}

int _curFreq = 0;
void setNote(uint16_t freq) {
  if (freq == _curFreq) return;
  _curFreq = freq;
  if (freq == 0) {
    ledcWrite(AUDIO_CH, 0);
  } else {
    ledcSetup(AUDIO_CH, freq, 8);
    ledcAttachPin(AUDIO_PIN, AUDIO_CH);
    ledcWrite(AUDIO_CH, music.volume / 2);
  }
}

void beep(uint16_t freq, int ms) {
  setNote(freq);
  delay(ms);
  setNote(0);
}

void setBrightness(uint8_t v) {
  brightness = v;
  ledcWrite(1, brightness);
}

void mapTouch(TouchPoint p, int16_t& sx, int16_t& sy) {
  if (touchBus == TB_TFT) {
    // tft.getTouch already returns screen pixels
    sx = constrain(p.x, 0, W - 1);
    sy = constrain(p.y, 0, H - 1);
    return;
  }
  sx = map(p.x, CAL_X_MIN, CAL_X_MAX, 0, W - 1);
  sy = map(p.y, CAL_Y_MIN, CAL_Y_MAX, 0, H - 1);
  sx = constrain(sx, 0, W - 1);
  sy = constrain(sy, 0, H - 1);
}

bool inRect(int16_t px, int16_t py, int x, int y, int w, int h) {
  return px >= x && px < x + w && py >= y && py < y + h;
}

void fillProgressBar(int x, int y, int w, int h, int pct, uint16_t fill, uint16_t bg) {
  tft.fillRoundRect(x, y, w, h, h / 2, bg);
  int fw = w * constrain(pct, 0, 100) / 100;
  if (fw > 0) tft.fillRoundRect(x, y, fw, h, h / 2, fill);
}

uint16_t alphaBlend(uint8_t a, uint16_t fg, uint16_t bg) {
  uint8_t fr = (fg >> 11) & 0x1F, fg_ = (fg >> 5) & 0x3F, fb = fg & 0x1F;
  uint8_t br = (bg >> 11) & 0x1F, bg_ = (bg >> 5) & 0x3F, bb = bg & 0x1F;
  uint8_t or_ = (fr * a + br * (255 - a)) / 255;
  uint8_t og = (fg_ * a + bg_ * (255 - a)) / 255;
  uint8_t ob = (fb * a + bb * (255 - a)) / 255;
  return (or_ << 11) | (og << 5) | ob;
}

void bleSend(const String& txt) {
  if (!bleConn || !bleTX) return;
  bleTX->setValue(txt.c_str());
  bleTX->notify();
}

String statusJson() {
  char buf[220];
  snprintf(buf, sizeof(buf),
    "{\"name\":\"%s\",\"wifi\":%s,\"ssid\":\"%s\",\"ble\":%s,\"bat\":100,\"h\":%d,\"m\":%d,\"scr\":%d}",
    SOS_DEVICE_NAME,
    wifiOK ? "true" : "false",
    wifiSSID.c_str(),
    bleConn ? "true" : "false",
    clkH, clkM, (int)curScr);
  return String(buf);
}

void updateInfoChar() {
  if (!bleInfo) return;
  String j = statusJson();
  bleInfo->setValue(j.c_str());
}

enum IconType { IC_CLOCK, IC_MSG, IC_MUSIC, IC_WIFI, IC_SETTINGS, IC_PHONE };
struct AppDef { const char* name; IconType icon; uint16_t color; Screen scr; };
AppDef APPS[6];

void initApps() {
  APPS[0] = {"Clock", IC_CLOCK, cBlue, SCR_CLOCK};
  APPS[1] = {"Messages", IC_MSG, cGreen, SCR_MSGS};
  APPS[2] = {"Music", IC_MUSIC, cOrange, SCR_MUSIC};
  APPS[3] = {"Wi-Fi", IC_WIFI, cTeal, SCR_WIFI};
  APPS[4] = {"Phone", IC_PHONE, cPurple, SCR_PHONE};
  APPS[5] = {"Settings", IC_SETTINGS, cGray, SCR_SETTINGS};
}

// iPhone-like 3×2 home grid on 320×240
#define ICON_S   54
#define GRID_COLS 3
#define GRID_ROWS 2
#define GRID_TOP  34
#define GRID_GAP_X 18
#define GRID_GAP_Y 16
#define DOCK_Y   198

static void gridCellCenter(int idx, int& cx, int& cy) {
  int col = idx % GRID_COLS;
  int row = idx / GRID_COLS;
  int totalW = GRID_COLS * ICON_S + (GRID_COLS - 1) * GRID_GAP_X;
  int x0 = (W - totalW) / 2;
  cx = x0 + col * (ICON_S + GRID_GAP_X) + ICON_S / 2;
  cy = GRID_TOP + row * (ICON_S + 18 + GRID_GAP_Y) + ICON_S / 2;
}

void drawArcFan(int cx, int cy, int rad, int deg0, int deg1, uint16_t col) {
  float PI2 = 3.1415926f;
  for (int deg = deg0; deg <= deg1; deg++) {
    float ang = deg * PI2 / 180.0f;
    int px = cx + (int)(rad * sinf(ang));
    int py = cy - (int)(rad * cosf(ang));
    tft.drawPixel(px, py, col);
    tft.drawPixel(px + 1, py, col);
  }
}

void drawStatusWifiIcon(int cx, int cy, bool on) {
  uint16_t col = on ? cWhite : cGray;
  tft.fillCircle(cx, cy + 5, 1, col);
  drawArcFan(cx, cy + 5, 4, -50, 50, col);
  drawArcFan(cx, cy + 5, 7, -55, 55, col);
  if (!on) {
    tft.drawLine(cx - 7, cy - 5, cx + 7, cy + 7, cGray);
  }
}

void drawStatusBleIcon(int cx, int cy, bool on) {
  uint16_t col = on ? cBlue : cGray;
  // Bluetooth rune
  tft.drawLine(cx, cy - 6, cx, cy + 6, col);
  tft.drawLine(cx, cy - 6, cx + 4, cy - 2, col);
  tft.drawLine(cx + 4, cy - 2, cx - 4, cy + 2, col);
  tft.drawLine(cx - 4, cy - 2, cx + 4, cy + 2, col);
  tft.drawLine(cx + 4, cy + 2, cx, cy + 6, col);
}

void drawAppIcon(int cx, int cy, int s, uint16_t bgCol, IconType type) {
  int r = max(12, s * 22 / 100); // iOS squircle-ish radius
  int h2 = s / 2;
  tft.fillRoundRect(cx - h2 + 1, cy - h2 + 2, s, s, r, tft.color565(0, 0, 8));
  tft.fillRoundRect(cx - h2, cy - h2, s, s, r, bgCol);
  uint16_t hi = alphaBlend(70, 0xFFFF, bgCol);
  tft.drawFastHLine(cx - h2 + r, cy - h2 + 1, s - 2 * r, hi);
  tft.drawFastHLine(cx - h2 + r, cy - h2 + 2, s - 2 * r, alphaBlend(30, 0xFFFF, bgCol));

  uint16_t fg = 0xFFFF;

  switch (type) {
    case IC_CLOCK: {
      tft.drawCircle(cx, cy, 12, fg);
      tft.drawCircle(cx, cy, 11, fg);
      tft.drawLine(cx, cy, cx, cy - 7, fg);          // 12
      tft.drawLine(cx, cy, cx + 6, cy + 2, fg);      // ~4
      tft.fillCircle(cx, cy, 2, fg);
      break;
    }
    case IC_MSG: {
      tft.fillRoundRect(cx - 12, cy - 8, 24, 16, 5, fg);
      tft.fillTriangle(cx - 4, cy + 7, cx - 10, cy + 14, cx + 4, cy + 7, fg);
      tft.fillCircle(cx - 6, cy, 2, bgCol);
      tft.fillCircle(cx, cy, 2, bgCol);
      tft.fillCircle(cx + 6, cy, 2, bgCol);
      break;
    }
    case IC_MUSIC: {
      // Centered beamed eighth notes
      int L = cx - 6, R = cx + 7;
      int top = cy - 9;
      tft.fillRect(L, top + 3, 3, 14, fg);
      tft.fillRect(R, top, 3, 14, fg);
      tft.fillRect(L, top, 13, 3, fg);
      tft.fillCircle(L - 3, top + 16, 5, fg);
      tft.fillCircle(R - 3, top + 13, 5, fg);
      break;
    }
    case IC_WIFI: {
      // Centered on icon midpoint (not dropped low)
      int base = cy + 4;
      tft.fillCircle(cx, base, 2, fg);
      drawArcFan(cx, base, 6, -55, 55, fg);
      drawArcFan(cx, base, 10, -55, 55, fg);
      drawArcFan(cx, base, 14, -55, 55, fg);
      break;
    }
    case IC_SETTINGS: {
      tft.fillCircle(cx, cy, 11, fg);
      tft.fillCircle(cx, cy, 5, bgCol);
      for (int a = 0; a < 360; a += 45) {
        float ang = a * 3.1415926f / 180.0f;
        int tx = cx + (int)(12.0f * cosf(ang));
        int ty = cy + (int)(12.0f * sinf(ang));
        tft.fillRoundRect(tx - 2, ty - 2, 5, 5, 1, fg);
      }
      tft.fillCircle(cx, cy, 4, bgCol);
      tft.drawCircle(cx, cy, 5, fg);
      break;
    }
    case IC_PHONE: {
      tft.fillRoundRect(cx - 8, cy - 12, 16, 24, 4, fg);
      tft.fillRoundRect(cx - 6, cy - 9, 12, 16, 2, bgCol);
      tft.fillCircle(cx, cy + 9, 2, bgCol);
      break;
    }
  }
}

bool iconHit(int16_t px, int16_t py, int idx) {
  int cx, cy;
  gridCellCenter(idx, cx, cy);
  return inRect(px, py, cx - ICON_S / 2 - 4, cy - ICON_S / 2 - 4, ICON_S + 8, ICON_S + 22);
}

void drawStatusBar() {
  tft.fillRect(0, 0, W, SB, cBG);

  // Time — top left (always live)
  tft.setTextColor(cWhite, cBG);
  tft.setTextDatum(ML_DATUM);
  tft.setTextFont(2);
  tft.setTextSize(1);
  tft.drawString(timeStr(), 6, SB / 2);

  // Top-right: BLE · Wi-Fi · Battery
  int rx = W - 6;
  // Battery
  tft.drawRoundRect(rx - 20, 6, 17, 10, 2, cWhite);
  tft.fillRect(rx - 3, 8, 2, 6, cWhite);
  tft.fillRoundRect(rx - 18, 8, 13, 6, 1, cGreen);
  rx -= 28;

  // Wi-Fi glyph
  drawStatusWifiIcon(rx - 6, SB / 2, wifiOK);
  rx -= 18;

  // BLE glyph
  drawStatusBleIcon(rx - 5, SB / 2, bleConn);
}

void drawBack() {
  tft.fillTriangle(8, 34, 16, 28, 16, 40, cBlue);
  tft.setTextColor(cBlue, cCard);
  tft.setTextDatum(ML_DATUM);
  tft.setTextFont(2);
  tft.drawString("Back", 20, 34);
}

bool backHit(int16_t px, int16_t py) {
  return inRect(px, py, 0, 22, 70, 28);
}

void drawHeader(const char* title) {
  tft.fillRect(0, SB, W, 28, cCard);
  tft.drawFastHLine(0, SB + 27, W, cHair);
  tft.setTextColor(cWhite, cCard);
  tft.setTextDatum(MC_DATUM);
  tft.setTextFont(2);
  tft.drawString(title, 160, SB + 14);
  drawBack();
}

void drawNotif() {
  if (!notifVisible) return;
  tft.fillRoundRect(8, SB + 4, W - 16, 44, 12, cElev);
  tft.drawRoundRect(8, SB + 4, W - 16, 44, 12, notif.color);
  tft.fillRoundRect(8, SB + 4, 4, 44, 2, notif.color);
  tft.setTextColor(cWhite, cElev);
  tft.setTextDatum(ML_DATUM);
  tft.setTextFont(2);
  tft.drawString(notif.title, 20, SB + 16);
  tft.setTextColor(cSub, cElev);
  tft.setTextFont(1);
  String b = notif.body.length() > 40 ? notif.body.substring(0, 40) + "..." : notif.body;
  tft.drawString(b, 20, SB + 34);
}

void drawWallpaper() {
  for (int y = SB; y < H; y++) {
    uint8_t v = 10 + (y - SB) / 8;
    tft.drawFastHLine(0, y, W, tft.color565(v, v, min(v + 8, 40)));
  }
}

void drawHome() {
  drawWallpaper();
  for (int i = 0; i < 6; i++) {
    int cx, cy;
    gridCellCenter(i, cx, cy);
    drawAppIcon(cx, cy, ICON_S, APPS[i].color, APPS[i].icon);
    tft.setTextColor(cWhite, cBG);
    tft.setTextDatum(TC_DATUM);
    tft.setTextFont(1);
    tft.drawString(APPS[i].name, cx, cy + ICON_S / 2 + 4);
  }

  // iPhone-style dock with favorite apps
  tft.fillRoundRect(12, DOCK_Y, W - 24, 36, 16, cDock);
  tft.drawRoundRect(12, DOCK_Y, W - 24, 36, 16, cBorder);
  const int dockApps[4] = {1, 2, 3, 5}; // Messages Music Wi-Fi Settings
  for (int i = 0; i < 4; i++) {
    int dx = 36 + i * 72;
    int dy = DOCK_Y + 18;
    drawAppIcon(dx, dy, 28, APPS[dockApps[i]].color, APPS[dockApps[i]].icon);
  }
}

void drawMsgs() {
  tft.fillRect(0, SB, W, H - SB, cBG);
  drawHeader("Messages");
  int y = SB + 36;
  if (msgCount == 0) {
    tft.setTextColor(cSub, cBG);
    tft.setTextDatum(MC_DATUM);
    tft.setTextFont(2);
    tft.drawString("No messages yet", 160, 120);
    tft.setTextFont(1);
    tft.drawString("Connect from your iPhone to send", 160, 142);
    return;
  }
  int start = max(0, msgCount - 6);
  for (int i = start; i < msgCount; i++) {
    bool me = !msgs[i].fromPhone;
    int bx = me ? 70 : 10;
    uint16_t bubble = me ? cBlue : cElev;
    tft.fillRoundRect(bx, y, 240, 28, 10, bubble);
    tft.setTextColor(cWhite, bubble);
    tft.setTextDatum(ML_DATUM);
    tft.setTextFont(1);
    String t = msgs[i].text.length() > 34 ? msgs[i].text.substring(0, 34) + "..." : msgs[i].text;
    tft.drawString(t, bx + 10, y + 14);
    y += 32;
  }
}

void drawMusic() {
  tft.fillRect(0, SB, W, H - SB, cBG);
  drawHeader("Music");
  tft.fillRoundRect(20, 64, 90, 90, 18, SONG_COLORS[music.track]);
  tft.fillCircle(65, 109, 18, cWhite);
  tft.fillTriangle(60, 100, 60, 118, 78, 109, SONG_COLORS[music.track]);

  tft.setTextColor(cWhite, cBG);
  tft.setTextDatum(ML_DATUM);
  tft.setTextFont(2);
  String title = (nowRemote && nowTitle.length()) ? nowTitle : String(SONG_NAMES[music.track]);
  if (title.length() > 18) title = title.substring(0, 18) + "...";
  tft.drawString(title, 130, 78);
  tft.setTextColor(cSub, cBG);
  tft.setTextFont(1);
  String sub = nowRemote
    ? (nowArtist.length() ? nowArtist : (music.playing ? "iPhone / AirPods" : "Paused"))
    : (music.playing ? "Now Playing" : "Paused");
  if (sub.length() > 22) sub = sub.substring(0, 22) + "...";
  tft.drawString(sub, 130, 98);
  fillProgressBar(130, 118, 170, 6, music.progress, cWhite, cElev);

  // controls
  tft.fillRoundRect(70, 175, 50, 36, 12, cElev);
  tft.fillRoundRect(135, 170, 50, 46, 16, cBlue);
  tft.fillRoundRect(200, 175, 50, 36, 12, cElev);
  tft.setTextColor(cWhite, cElev);
  tft.setTextDatum(MC_DATUM);
  tft.setTextFont(2);
  tft.drawString("<", 95, 193);
  tft.drawString(">", 225, 193);
  tft.setTextColor(cWhite, cBlue);
  tft.drawString(music.playing ? "II" : ">", 160, 193);
}

void drawKeyboard() {
  const char** rows = kbShift ? KB_HI : KB_LO;
  for (int r = 0; r < 3; r++) {
    int n = strlen(rows[r]);
    int rowW = n * (KB_KW + KB_GAP) - KB_GAP;
    int x0 = (W - rowW) / 2;
    for (int c = 0; c < n; c++) {
      int x = x0 + c * (KB_KW + KB_GAP);
      int y = KB_Y + r * (KB_KH + KB_GAP);
      tft.fillRoundRect(x, y, KB_KW, KB_KH, 5, cElev);
      tft.setTextColor(cWhite, cElev);
      tft.setTextDatum(MC_DATUM);
      tft.setTextFont(1);
      char ch[2] = {rows[r][c], 0};
      tft.drawString(ch, x + KB_KW / 2, y + KB_KH / 2);
    }
  }
  tft.fillRoundRect(12, KB_Y + 3 * (KB_KH + KB_GAP), 56, KB_KH, 5, cElev);
  tft.fillRoundRect(76, KB_Y + 3 * (KB_KH + KB_GAP), 168, KB_KH, 5, cElev);
  tft.fillRoundRect(252, KB_Y + 3 * (KB_KH + KB_GAP), 56, KB_KH, 5, cBlue);
  tft.setTextDatum(MC_DATUM);
  tft.setTextFont(1);
  tft.setTextColor(cWhite, cElev);
  tft.drawString(kbShift ? "ABC" : "abc", 40, KB_Y + 3 * (KB_KH + KB_GAP) + KB_KH / 2);
  tft.drawString("space", 160, KB_Y + 3 * (KB_KH + KB_GAP) + KB_KH / 2);
  tft.setTextColor(cWhite, cBlue);
  tft.drawString("Join", 280, KB_Y + 3 * (KB_KH + KB_GAP) + KB_KH / 2);
}

void startWifiJoin(const String& ssid, const String& pass) {
  wifiSSID = ssid;
  wifiPass = pass;
  prefs.putString("ssid", wifiSSID);
  prefs.putString("pass", wifiPass);
  wifiJoining = true;
  wifiOK = false;
  wifiJoinTimer = millis();
  wifiSub = WS_CONNECTING;
  WiFi.disconnect(true);
  delay(50);
  WiFi.begin(wifiSSID.c_str(), wifiPass.c_str());
  needsRedraw = true;
  bleSend(String("ACK:WIFI_JOINING:") + wifiSSID);
}

void drawWifi() {
  tft.fillRect(0, SB, W, H - SB, cBG);
  drawHeader("Wi-Fi");

  if (wifiSub == WS_CONNECTING) {
    tft.setTextColor(cWhite, cBG);
    tft.setTextDatum(MC_DATUM);
    tft.setTextFont(2);
    tft.drawString("Connecting", 160, 110);
    tft.setTextColor(cSub, cBG);
    tft.setTextFont(1);
    tft.drawString(wifiSSID, 160, 132);
    fillProgressBar(60, 160, 200, 8, (millis() / 40) % 100, cBlue, cElev);
    return;
  }

  if (wifiSub == WS_PASSWORD) {
    tft.setTextColor(cSub, cBG);
    tft.setTextDatum(TC_DATUM);
    tft.setTextFont(1);
    tft.drawString(wifiSSID.length() ? wifiSSID : "Network", 160, SB + 36);
    tft.fillRoundRect(16, 70, 288, 18, 6, cElev);
    tft.setTextColor(cWhite, cElev);
    tft.setTextDatum(ML_DATUM);
    String shown = kbInput;
    for (size_t i = 0; i < shown.length(); i++) shown.setCharAt(i, '*');
    if ((millis() / 500) % 2) shown += "|";
    tft.drawString(shown.length() ? shown : "Password", 24, 79);
    drawKeyboard();
    return;
  }

  // list
  tft.fillRoundRect(12, SB + 36, 296, 28, 10, wifiOK ? tft.color565(20, 40, 28) : cElev);
  tft.setTextColor(cWhite, wifiOK ? tft.color565(20, 40, 28) : cElev);
  tft.setTextDatum(ML_DATUM);
  tft.setTextFont(1);
  String line = wifiOK ? ("Connected  " + wifiSSID) : "Not connected";
  tft.drawString(line, 24, SB + 50);

  tft.fillRoundRect(220, SB + 40, 80, 20, 8, cBlue);
  tft.setTextColor(cWhite, cBlue);
  tft.setTextDatum(MC_DATUM);
  tft.drawString("Scan", 260, SB + 50);

  int y = SB + 72;
  int show = min(netCount, 5);
  for (int i = 0; i < show; i++) {
    tft.fillRoundRect(12, y, 296, 24, 8, cCard);
    tft.setTextColor(cWhite, cCard);
    tft.setTextDatum(ML_DATUM);
    tft.setTextFont(1);
    tft.drawString(nets[i].ssid, 22, y + 12);
    tft.setTextDatum(MR_DATUM);
    tft.setTextColor(cSub, cCard);
    char rb[8];
    snprintf(rb, sizeof(rb), "%d", (int)nets[i].rssi);
    tft.drawString(rb, 298, y + 12);
    y += 28;
  }
  if (netCount == 0) {
    tft.setTextColor(cSub, cBG);
    tft.setTextDatum(MC_DATUM);
    tft.setTextFont(1);
    tft.drawString("Tap Scan to find networks", 160, 150);
  }
}

void drawClock() {
  tft.fillRect(0, SB, W, H - SB, cBG);
  drawHeader("Clock");
  tft.setTextColor(cWhite, cBG);
  tft.setTextDatum(MC_DATUM);
  tft.setTextFont(7);
  tft.drawString(timeStrFull(), 160, 120);
  tft.setTextFont(2);
  tft.setTextColor(cSub, cBG);
  tft.drawString(ntpOK ? "Synced with network time" : "Local clock", 160, 170);
  if (wifiOK) {
    tft.setTextFont(1);
    tft.drawString(wifiSSID, 160, 192);
  }
}

void drawSettings() {
  tft.fillRect(0, SB, W, H - SB, cBG);
  drawHeader("Settings");

  auto row = [&](int y, const char* label, const String& value) {
    tft.fillRoundRect(12, y, 296, 36, 12, cCard);
    tft.setTextColor(cWhite, cCard);
    tft.setTextDatum(ML_DATUM);
    tft.setTextFont(2);
    tft.drawString(label, 24, y + 18);
    tft.setTextColor(cSub, cCard);
    tft.setTextDatum(MR_DATUM);
    tft.setTextFont(1);
    tft.drawString(value, 296, y + 18);
  };

  row(SB + 40, "Device", SOS_DEVICE_NAME);
  row(SB + 84, "Bluetooth", bleConn ? "Connected" : "Advertising");
  row(SB + 128, "Wi-Fi", wifiOK ? wifiSSID : "Off");
  row(SB + 172, "Brightness", String(brightness));
}

void drawPhone() {
  tft.fillRect(0, SB, W, H - SB, cBG);
  drawHeader("Phone");

  tft.fillRoundRect(24, SB + 34, W - 48, 28, 10, cElev);
  tft.setTextColor(cWhite, cElev);
  tft.setTextDatum(MC_DATUM);
  tft.setTextFont(2);
  tft.drawString(dialBuf.length() ? dialBuf : "Enter number", 160, SB + 48);

  const char* keys = "123456789*0#";
  for (int i = 0; i < 12; i++) {
    int col = i % 3, row = i / 3;
    int x = 50 + col * 74;
    int y = 92 + row * 32;
    tft.fillRoundRect(x, y, 64, 28, 10, cCard);
    tft.setTextColor(cWhite, cCard);
    tft.setTextDatum(MC_DATUM);
    tft.setTextFont(2);
    char s[2] = {keys[i], 0};
    tft.drawString(s, x + 32, y + 14);
  }
  tft.fillRoundRect(50, 220, 100, 16, 8, cElev);
  tft.fillRoundRect(170, 214, 100, 24, 12, cGreen);
  tft.setTextColor(cSub, cElev);
  tft.setTextFont(1);
  tft.drawString("Delete", 100, 228);
  tft.setTextColor(cWhite, cGreen);
  tft.setTextFont(2);
  tft.drawString("Call", 220, 226);
}

void handlePhoneTouch(int16_t x, int16_t y) {
  if (backHit(x, y)) { goHome(); return; }
  const char* keys = "123456789*0#";
  for (int i = 0; i < 12; i++) {
    int col = i % 3, row = i / 3;
    int kx = 50 + col * 74;
    int ky = 92 + row * 32;
    if (inRect(x, y, kx, ky, 64, 28)) {
      if (dialBuf.length() < 16) dialBuf += keys[i];
      beep(700 + (i % 5) * 40, 20);
      needsRedraw = true;
      return;
    }
  }
  if (inRect(x, y, 50, 220, 100, 16)) {
    if (dialBuf.length()) dialBuf.remove(dialBuf.length() - 1);
    needsRedraw = true;
    return;
  }
  if (inRect(x, y, 170, 214, 100, 24)) {
    if (dialBuf.length() == 0) {
      showNotif("Phone", "Enter a number first", cOrange);
      return;
    }
    bleSend(String("CALL:") + dialBuf);
    pushMsg(String("Calling ") + dialBuf, false);
    showNotif("Calling", dialBuf, cGreen);
    beep(980, 80);
  }
}

void render() {
  if (!needsRedraw && curScr != SCR_CLOCK && !(curScr == SCR_MUSIC && music.playing)) return;
  if (needsRedraw) {
    drawStatusBar();
    switch (curScr) {
      case SCR_HOME: drawHome(); break;
      case SCR_MSGS: drawMsgs(); break;
      case SCR_MUSIC: drawMusic(); break;
      case SCR_WIFI: drawWifi(); break;
      case SCR_CLOCK: drawClock(); break;
      case SCR_SETTINGS: drawSettings(); break;
      case SCR_PHONE: drawPhone(); break;
    }
    drawNotif();
    needsRedraw = false;
  } else if (curScr == SCR_CLOCK) {
    tft.fillRect(40, 90, 240, 50, cBG);
    tft.setTextColor(cWhite, cBG);
    tft.setTextDatum(MC_DATUM);
    tft.setTextFont(7);
    tft.drawString(timeStrFull(), 160, 120);
    drawStatusBar();
  }
}

void handleHomeTouch(int16_t x, int16_t y) {
  for (int i = 0; i < 6; i++) {
    if (iconHit(x, y, i)) {
      if (APPS[i].scr == SCR_WIFI) wifiSub = WS_LIST;
      if (APPS[i].scr == SCR_PHONE) dialBuf = "";
      goTo(APPS[i].scr);
      beep(880, 18);
      return;
    }
  }
  // Dock shortcuts
  if (y >= DOCK_Y) {
    const int dockApps[4] = {1, 2, 3, 5};
    for (int i = 0; i < 4; i++) {
      int dx = 36 + i * 72;
      if (inRect(x, y, dx - 18, DOCK_Y, 36, 36)) {
        int ai = dockApps[i];
        if (APPS[ai].scr == SCR_WIFI) wifiSub = WS_LIST;
        goTo(APPS[ai].scr);
        beep(880, 18);
        return;
      }
    }
  }
}

void handleMusicTouch(int16_t x, int16_t y) {
  if (backHit(x, y)) { goHome(); return; }
  if (inRect(x, y, 135, 170, 50, 46)) {
    music.playing = !music.playing;
    if (music.playing) {
      music.noteTimer = millis();
      music.progTimer = millis();
      setNote(SONGS[music.track][music.noteIdx].freq);
    } else {
      setNote(0);
    }
    needsRedraw = true;
    return;
  }
  if (inRect(x, y, 70, 175, 50, 36)) {
    music.track = (music.track + SONG_COUNT - 1) % SONG_COUNT;
    music.noteIdx = 0;
    music.progress = 0;
    if (music.playing) setNote(SONGS[music.track][0].freq);
    needsRedraw = true;
    return;
  }
  if (inRect(x, y, 200, 175, 50, 36)) {
    music.track = (music.track + 1) % SONG_COUNT;
    music.noteIdx = 0;
    music.progress = 0;
    if (music.playing) setNote(SONGS[music.track][0].freq);
    needsRedraw = true;
  }
}

void scanWifi() {
  wifiScanning = true;
  needsRedraw = true;
  render();
  int n = WiFi.scanNetworks();
  netCount = 0;
  for (int i = 0; i < n && netCount < 16; i++) {
    nets[netCount].ssid = WiFi.SSID(i);
    nets[netCount].rssi = WiFi.RSSI(i);
    netCount++;
  }
  wifiScanning = false;
  needsRedraw = true;
}

bool handleKeyboardTouch(int16_t x, int16_t y) {
  const char** rows = kbShift ? KB_HI : KB_LO;
  for (int r = 0; r < 3; r++) {
    int n = strlen(rows[r]);
    int rowW = n * (KB_KW + KB_GAP) - KB_GAP;
    int x0 = (W - rowW) / 2;
    for (int c = 0; c < n; c++) {
      int kx = x0 + c * (KB_KW + KB_GAP);
      int ky = KB_Y + r * (KB_KH + KB_GAP);
      if (inRect(x, y, kx, ky, KB_KW, KB_KH)) {
        if (kbInput.length() < 63) kbInput += rows[r][c];
        needsRedraw = true;
        return true;
      }
    }
  }
  int yb = KB_Y + 3 * (KB_KH + KB_GAP);
  if (inRect(x, y, 12, yb, 56, KB_KH)) { kbShift = !kbShift; needsRedraw = true; return true; }
  if (inRect(x, y, 76, yb, 168, KB_KH)) { if (kbInput.length() < 63) kbInput += ' '; needsRedraw = true; return true; }
  if (inRect(x, y, 252, yb, 56, KB_KH)) {
    String ssid = (selNet >= 0 && selNet < netCount) ? nets[selNet].ssid : wifiSSID;
    if (ssid.length() == 0) ssid = WIFI_SSID_DEFAULT;
    startWifiJoin(ssid, kbInput);
    return true;
  }
  // backspace area: long press top field left — tap left of password field
  if (inRect(x, y, 16, 70, 40, 18) && kbInput.length()) {
    kbInput.remove(kbInput.length() - 1);
    needsRedraw = true;
    return true;
  }
  return false;
}

void handleWifiTouch(int16_t x, int16_t y) {
  if (backHit(x, y)) {
    if (wifiSub == WS_PASSWORD || wifiSub == WS_CONNECTING) {
      wifiSub = WS_LIST;
      needsRedraw = true;
    } else {
      goHome();
    }
    return;
  }
  if (wifiSub == WS_PASSWORD) {
    handleKeyboardTouch(x, y);
    return;
  }
  if (wifiSub == WS_CONNECTING) return;

  if (inRect(x, y, 220, SB + 40, 80, 20)) {
    scanWifi();
    return;
  }

  int y0 = SB + 72;
  for (int i = 0; i < min(netCount, 5); i++) {
    if (inRect(x, y, 12, y0, 296, 24)) {
      selNet = i;
      wifiSSID = nets[i].ssid;
      kbInput = "";
      kbShift = false;
      wifiSub = WS_PASSWORD;
      needsRedraw = true;
      return;
    }
    y0 += 28;
  }
}

void handleTouch() {
  TouchPoint p{};
  bool down = touchRead(p);

  if (!down) {
    txTouched = false;
    txHandled = false;
    return;
  }

  if (txHandled) return;
  unsigned long now = millis();
  if (now - txTime < TX_DEBOUNCE) return;
  txTime = now;
  txHandled = true;
  txTouched = true;

  mapTouch(p, txX, txY);

  if (notifVisible && txY >= SB + 2 && txY <= SB + 50) {
    notifVisible = false;
    needsRedraw = true;
    return;
  }

  switch (curScr) {
    case SCR_HOME: handleHomeTouch(txX, txY); break;
    case SCR_MSGS: if (backHit(txX, txY)) goHome(); break;
    case SCR_MUSIC: handleMusicTouch(txX, txY); break;
    case SCR_WIFI: handleWifiTouch(txX, txY); break;
    case SCR_CLOCK: if (backHit(txX, txY)) goHome(); break;
    case SCR_PHONE: handlePhoneTouch(txX, txY); break;
    case SCR_SETTINGS:
      if (backHit(txX, txY)) goHome();
      else if (inRect(txX, txY, 12, SB + 172, 296, 36)) {
        brightness = brightness > 200 ? 80 : (brightness > 120 ? 255 : 160);
        setBrightness(brightness);
        prefs.putUChar("bright", brightness);
        needsRedraw = true;
      }
      break;
  }
}

void updateMusic() {
  if (!music.playing) return;
  unsigned long now = millis();
  if (now - music.progTimer > 300) {
    music.progTimer = now;
    music.progress = (music.progress + 1) % 101;
    if (curScr == SCR_MUSIC) fillProgressBar(130, 118, 170, 6, music.progress, cWhite, cElev);
  }
  const Note* song = SONGS[music.track];
  int slen = SONG_LENS[music.track];
  if (music.noteIdx >= slen) {
    music.noteIdx = 0;
    setNote(0);
    return;
  }
  Note n = song[music.noteIdx];
  if (now - music.noteTimer >= n.dur) {
    music.noteTimer = now;
    music.noteIdx++;
    if (music.noteIdx < slen) setNote(song[music.noteIdx].freq);
    else {
      music.noteIdx = 0;
      setNote(song[0].freq);
    }
  }
}

void updateTime() {
  unsigned long now = millis();
  if (now - lastSecMs < 1000) return;
  lastSecMs = now;

  static uint8_t ntpRetry = 0;
  if (wifiOK && !ntpOK && (ntpRetry < 8) && (clkS % 15 == 0)) {
    ntpRetry++;
    beginNtp();
  }

  if (ntpOK || wifiOK) {
    struct tm t;
    if (getLocalTime(&t, 20)) {
      clkH = t.tm_hour;
      clkM = t.tm_min;
      clkS = t.tm_sec;
      ntpOK = true;
    } else if (!ntpOK) {
      clkS++;
      if (clkS >= 60) { clkS = 0; clkM++; }
      if (clkM >= 60) { clkM = 0; clkH = (clkH + 1) % 24; }
    }
  } else {
    clkS++;
    if (clkS >= 60) { clkS = 0; clkM++; }
    if (clkM >= 60) { clkM = 0; clkH = (clkH + 1) % 24; }
  }

  if (clkS == 0) saveClockPrefs();

  // Live status-bar clock on every screen
  drawStatusBar();
  if (curScr == SCR_CLOCK) {
    tft.fillRect(40, 90, 240, 50, cBG);
    tft.setTextColor(cWhite, cBG);
    tft.setTextDatum(MC_DATUM);
    tft.setTextFont(7);
    tft.drawString(timeStrFull(), 160, 120);
  }
}

void beginNtp() {
  // Central Europe with DST (matches your laptop TZ)
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();
  configTime(0, 0, "pool.ntp.org", "time.google.com", "time.nist.gov");
  struct tm t;
  if (getLocalTime(&t, 5000)) {
    ntpOK = true;
    clkH = t.tm_hour;
    clkM = t.tm_min;
    clkS = t.tm_sec;
    saveClockPrefs();
    Serial.printf("NTP OK %02d:%02d:%02d\n", clkH, clkM, clkS);
  } else {
    Serial.println("NTP wait");
  }
}

void checkWifi() {
  if (wifiJoining) {
    if (WiFi.status() == WL_CONNECTED) {
      wifiJoining = false;
      wifiOK = true;
      wifiSub = WS_LIST;
      showNotif("Wi-Fi", "Connected to " + wifiSSID, cGreen);
      bleSend("EVT:WIFI_OK");
      updateInfoChar();
      beginNtp();
      needsRedraw = true;
    } else if (millis() - wifiJoinTimer > 15000) {
      wifiJoining = false;
      wifiOK = false;
      wifiSub = WS_PASSWORD;
      showNotif("Wi-Fi", "Could not connect", cRed);
      bleSend("EVT:WIFI_FAIL");
      needsRedraw = true;
    }
  } else if (wifiOK && WiFi.status() != WL_CONNECTED) {
    wifiOK = false;
    ntpOK = false;
    updateInfoChar();
    needsRedraw = true;
  }
}

void bleSendWifiList() {
  String out = "WIFI_LIST:";
  int n = WiFi.scanNetworks();
  netCount = 0;
  for (int i = 0; i < n && netCount < 16; i++) {
    nets[netCount].ssid = WiFi.SSID(i);
    nets[netCount].rssi = WiFi.RSSI(i);
    if (i) out += ";";
    out += nets[netCount].ssid;
    out += "|";
    out += String((int)nets[netCount].rssi);
    netCount++;
  }
  // Chunk if needed — keep under ~180 bytes for reliable notify
  if (out.length() > 180) out = out.substring(0, 180);
  bleSend(out);
  needsRedraw = true;
}

void handleCommand(String cmd) {
  cmd.trim();
  if (cmd == "PLAY") {
    music.playing = true;
    music.noteTimer = millis();
    if (!nowRemote) setNote(SONGS[music.track][music.noteIdx].freq);
    bleSend("ACK:PLAY");
  } else if (cmd == "PAUSE" || cmd == "STOP") {
    music.playing = false;
    setNote(0);
    bleSend(String("ACK:") + cmd);
  } else if (cmd == "NEXT") {
    music.track = (music.track + 1) % SONG_COUNT;
    music.noteIdx = 0;
    bleSend(String("ACK:TRACK:") + SONG_NAMES[music.track]);
  } else if (cmd == "PREV") {
    music.track = (music.track + SONG_COUNT - 1) % SONG_COUNT;
    music.noteIdx = 0;
    bleSend(String("ACK:TRACK:") + SONG_NAMES[music.track]);
  } else if (cmd == "HOME") {
    goHome();
    bleSend("ACK:HOME");
  } else if (cmd == "STATUS") {
    bleSend(String("STATUS:") + statusJson());
  } else if (cmd.startsWith("BRIGHT:")) {
    int v = cmd.substring(7).toInt();
    setBrightness((uint8_t)constrain(v, 20, 255));
    prefs.putUChar("bright", brightness);
    bleSend("ACK:BRIGHT");
  } else if (cmd.startsWith("VOLUME:")) {
    music.volume = (uint8_t)constrain(cmd.substring(7).toInt(), 0, 255);
    bleSend("ACK:VOLUME");
  } else if (cmd.startsWith("SCR:")) {
    String s = cmd.substring(4);
    s.toLowerCase();
    if (s == "home") goHome();
    else if (s == "music") goTo(SCR_MUSIC);
    else if (s == "wifi") { wifiSub = WS_LIST; goTo(SCR_WIFI); }
    else if (s == "msgs" || s == "messages") goTo(SCR_MSGS);
    else if (s == "clock") goTo(SCR_CLOCK);
    else if (s == "phone") { dialBuf = ""; goTo(SCR_PHONE); }
    else if (s == "settings") goTo(SCR_SETTINGS);
    bleSend("ACK:SCR");
  } else if (cmd.startsWith("NOWPLAYING:")) {
    String rest = cmd.substring(11);
    int p1 = rest.indexOf('|');
    int p2 = rest.indexOf('|', p1 + 1);
    if (p1 > 0 && p2 > p1) {
      nowTitle = rest.substring(0, p1);
      nowArtist = rest.substring(p1 + 1, p2);
      nowRemote = rest.substring(p2 + 1).toInt() != 0;
      music.playing = nowRemote;
      if (nowRemote) {
        setNote(0); // phone/AirPods play real audio; CYD is remote display
        goTo(SCR_MUSIC);
        showNotif(nowArtist.length() ? nowArtist : "Now Playing", nowTitle, cOrange);
      }
      bleSend("ACK:NOWPLAYING");
    }
  }
  needsRedraw = true;
}

void handleBlePayload(String msg) {
  msg.trim();
  if (msg.startsWith("CMD:")) {
    handleCommand(msg.substring(4));
    return;
  }
  if (msg.startsWith("CALL:")) {
    String num = msg.substring(5);
    dialBuf = num;
    goTo(SCR_PHONE);
    showNotif("Incoming control", String("Call ") + num, cGreen);
    bleSend(String("EVT:CALL:") + num);
    needsRedraw = true;
    return;
  }
  if (msg == "HANGUP") {
    showNotif("Phone", "Call ended", cGray);
    bleSend("ACK:HANGUP");
    needsRedraw = true;
    return;
  }
  if (msg == "WIFI:CLEAR") {
    prefs.remove("ssid");
    prefs.remove("pass");
    wifiSSID = "";
    wifiPass = "";
    WiFi.disconnect(true);
    wifiOK = false;
    bleSend("ACK:WIFI_CLEARED");
    needsRedraw = true;
    return;
  }
  if (msg == "WIFI:SCAN") {
    bleSend("ACK:WIFI_SCAN");
    bleSendWifiList();
    return;
  }
  if (msg.startsWith("WIFI:")) {
    String rest = msg.substring(5);
    int pipe = rest.indexOf('|');
    if (pipe > 0) {
      String ssid = rest.substring(0, pipe);
      String pass = rest.substring(pipe + 1);
      startWifiJoin(ssid, pass);
    } else {
      bleSend("ACK:WIFI_BAD_FORMAT");
    }
    return;
  }
  pushMsg(msg, true);
  bleSend("MSG:" + msg);
  bleSend("ACK:Got");
  if (curScr != SCR_MSGS) showNotif("Message", msg.length() > 32 ? msg.substring(0, 32) + "..." : msg, cGreen);
  else needsRedraw = true;
}

class BLESvrCB : public BLEServerCallbacks {
  void onConnect(BLEServer* s) override {
    bleConn = true;
    setLED(0, 40, 120);
    bleSend("EVT:BLE_CONNECTED");
    updateInfoChar();
  }
  void onDisconnect(BLEServer* s) override {
    bleConn = false;
    setLED(0, 0, 50);
    BLEDevice::startAdvertising();
    needsRedraw = true;
  }
};

class BLERxCB : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* c) override {
    String v = c->getValue().c_str();
    if (v.length() > 0 && v.length() < 255) {
      strncpy(bleMsgBuf, v.c_str(), 254);
      bleMsgBuf[v.length()] = '\0';
      bleNewMsg = true;
    }
  }
};

void setupBLE() {
  BLEDevice::init(SOS_DEVICE_NAME);
  bleServer = BLEDevice::createServer();
  bleServer->setCallbacks(new BLESvrCB());

  BLEService* svc = bleServer->createService(SOS_SVC);

  BLECharacteristic* rx = svc->createCharacteristic(
    SOS_RX,
    BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  rx->setCallbacks(new BLERxCB());

  bleTX = svc->createCharacteristic(
    SOS_TX,
    BLECharacteristic::PROPERTY_NOTIFY | BLECharacteristic::PROPERTY_READ);
  bleTX->addDescriptor(new BLE2902());

  bleInfo = svc->createCharacteristic(
    SOS_INFO,
    BLECharacteristic::PROPERTY_READ);
  updateInfoChar();

  svc->start();

  BLEAdvertising* adv = BLEDevice::getAdvertising();
  adv->addServiceUUID(SOS_SVC);
  adv->setScanResponse(true);
  adv->setMinPreferred(0x06);
  adv->setMaxPreferred(0x12);
  BLEDevice::startAdvertising();
}

void tryAutoWifi() {
  wifiSSID = prefs.getString("ssid", WIFI_SSID_DEFAULT);
  wifiPass = prefs.getString("pass", WIFI_PASS_DEFAULT);
  if (wifiSSID.length() == 0) return;
  if (wifiPass.length() == 0 && String(WIFI_PASS_DEFAULT).length() == 0) {
    // open Wi-Fi password UI with known SSID
    wifiSub = WS_PASSWORD;
    kbInput = "";
    curScr = SCR_WIFI;
    needsRedraw = true;
    showNotif("Wi-Fi", "Enter password for " + wifiSSID, cTeal);
    return;
  }
  startWifiJoin(wifiSSID, wifiPass);
}

void setup() {
  Serial.begin(115200);
  Serial.println("\nSmartOS CYD starting");

  prefs.begin("smartos", false);
  brightness = prefs.getUChar("bright", 230);
  loadClockPrefs();

  pinMode(LED_R, OUTPUT);
  pinMode(LED_G, OUTPUT);
  pinMode(LED_B, OUTPUT);
  setLED(80, 40, 120);

  // CYD backlight: force ON first (GPIO21; some clones use 27)
  pinMode(LCD_BL, OUTPUT);
  digitalWrite(LCD_BL, HIGH);
  pinMode(27, OUTPUT);
  digitalWrite(27, HIGH);

  ledcSetup(1, 5000, 8);
  ledcAttachPin(LCD_BL, 1);
  setBrightness(255);

  ledcSetup(AUDIO_CH, 1000, 8);
  ledcAttachPin(AUDIO_PIN, AUDIO_CH);
  ledcWrite(AUDIO_CH, 0);

  tft.init();
  tft.setRotation(1);
  // Visible smoke-test so a wrong driver still shows SOMETHING
  tft.fillScreen(TFT_RED);
  delay(120);
  tft.fillScreen(TFT_GREEN);
  delay(120);
  tft.fillScreen(TFT_BLUE);
  delay(120);
  initColors();
  initApps();

  // boot
  tft.fillScreen(cBG);
  for (int y = 0; y < H; y++) {
    uint8_t v = 8 + y / 6;
    tft.drawFastHLine(0, y, W, tft.color565(v, v, min(v + 10, 48)));
  }
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(cWhite, cBG);
  tft.setTextFont(4);
  tft.drawString("SmartOS", 160, 88);
  tft.setTextFont(2);
  tft.setTextColor(cSub, cBG);
  tft.drawString("for ESP32 CYD", 160, 118);
  for (int p = 0; p <= 100; p += 2) {
    fillProgressBar(70, 150, 180, 6, p, cBlue, cElev);
    delay(12);
  }

  touchBegin();
  Serial.println("Touch ready");

  WiFi.mode(WIFI_STA);
  setupBLE();
  pushMsg("SmartOS ready. Pair from iPhone.", false);

  tryAutoWifi();

  setLED(0, 0, 50);
  beep(880, 60);
  delay(30);
  beep(1175, 80);

  Serial.println("SmartOS ready");
  needsRedraw = true;
  lastSecMs = millis();
}

void loop() {
  if (bleNewMsg) {
    bleNewMsg = false;
    handleBlePayload(String(bleMsgBuf));
  }

  static bool prevBle = false;
  if (bleConn != prevBle) {
    prevBle = bleConn;
    showNotif("Bluetooth", bleConn ? "iPhone connected" : "Disconnected", bleConn ? cPurple : cGray);
    needsRedraw = true;
  }

  updateTime();
  handleTouch();
  checkWifi();
  updateMusic();

  if (notifVisible && millis() - notifTs > 4200) {
    notifVisible = false;
    needsRedraw = true;
  }

  render();
  delay(8);
}

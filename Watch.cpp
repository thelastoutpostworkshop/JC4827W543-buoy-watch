#include "Watch.h"
#include "Screen.h"
#include "WifiSetup.h"
#include "Touch.h"
#if BUOYWATCH_DEVELOPER
#include "Workshop.h"
#endif
#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <TAMC_GT911.h>
#include <Wire.h>
#include <WiFi.h>

namespace watch {
namespace {
constexpr int backlight = 1;
Arduino_ESP32QSPI bus(45, 47, 21, 48, 40, 39);
Arduino_NV3041A lcd(&bus, GFX_NOT_DEFINED, 0, true);
TAMC_GT911 panel(8, 4, 3, 38, screen::width, screen::height);
screen::View ui{};
uint16_t *frame;
bool touchReady, ready, dirty = true;
uint32_t changed, lastFrame;

bool readTouchReg(uint16_t address, uint8_t *data, size_t count) {
  Wire.beginTransmission(GT911_ADDR1);
  Wire.write(highByte(address));
  Wire.write(lowByte(address));
  if (Wire.endTransmission(false) || Wire.requestFrom(GT911_ADDR1,count) != count)
    return false;
  for (size_t i=0; i<count; ++i) data[i] = Wire.read();
  return true;
}

void pollTouch() {
  static uint32_t last;
  static Touch touch;
  uint32_t now = millis();
  if (!touchReady || now-last < 12) return;
  last = now;
  uint8_t report[6];
  // Between GT911 reports the ready bit is clear, even during a continuous swipe.
  if (!readTouchReg(GT911_POINT_INFO,report,sizeof report) || !(report[0]&0x80)) return;
  Wire.beginTransmission(GT911_ADDR1);
  Wire.write(highByte(GT911_POINT_INFO));
  Wire.write(lowByte(GT911_POINT_INFO));
  Wire.write(uint8_t(0));
  Wire.endTransmission();
  auto result = touch.update(report,now,ui,net::inSetup());
  if (result == Touch::None) return;
  if (result == Touch::Setup) net::requestSetup();
  changed = now;
  dirty = true;
}

void render() {
  const auto &r = ui.feed.data.best[ui.metric];
  bool showSea = !net::inSetup() && !(ui.detail && r.id[0]);
  if (!dirty && (!showSea || millis()-lastFrame < 65)) return;
  lastFrame = millis();
  if (dirty) {
    if (net::inSetup()) screen::setupPage(net::setupName(),net::setupPassword(),net::setupHint());
    else screen::draw(ui);
  }
  if (showSea) screen::ocean(lastFrame/1000.f,r.id[0]?r.wave:NAN,r.id[0]?r.period:NAN);
  int first = dirty ? 0 : screen::seaTop;
  int last = dirty ? screen::height : screen::seaBottom;
  lcd.draw16bitRGBBitmap(0,first,frame+first*screen::width,screen::width,last-first);
  dirty = false;
}
} // namespace

void begin() {
  Serial.begin(115200);
  pinMode(backlight,OUTPUT);
  digitalWrite(backlight,LOW);
  delay(400);
  Serial.printf("[BuoyWatch] boot, PSRAM %lu bytes\n",(unsigned long)ESP.getPsramSize());
  if (!lcd.begin(32000000)) { Serial.println("[LCD] init failed"); return; }
  lcd.fillScreen(0);
  digitalWrite(backlight,HIGH);
  frame = static_cast<uint16_t *>(ps_malloc(screen::width*screen::height*2));
  if (!frame || !startFeed()) {
    lcd.setTextSize(2);
    lcd.println("Enable OPI PSRAM and restart");
    Serial.println("[BuoyWatch] allocation failed");
    return;
  }
  screen::begin(frame);
  Wire.setBufferSize(256);
  panel.begin(GT911_ADDR1);
  Wire.setClock(400000);
  Wire.setTimeOut(15);
  uint8_t id[4]{};
  touchReady = readTouchReg(GT911_PRODUCT_ID,id,sizeof id) && !memcmp(id,"911",3);
  Serial.printf("[LCD] NV3041A initialized, GT911 %s\n",touchReady?"ready":"unavailable");
  net::begin();
  ui.automatic = true;
  changed = millis();
  ready = true;
}

void tick() {
  if (!ready) { delay(500); return; }
  net::tick();
  const char *hint = net::setupHint();
  bool online = WiFi.status() == WL_CONNECTED;
  static bool wasSetup = false;
  if (hint != ui.wifi || online != ui.online || wasSetup != net::inSetup()) {
    wasSetup = net::inSetup();
    ui.wifi = hint;
    ui.online = online;
    dirty = true;
    Serial.printf("[WiFi] %s\n",hint);
  }
  if (readFeed(ui.feed)) {
    static bool hadData = false;
    if (!hadData && ui.feed.data.reporting) changed = millis();
    hadData = ui.feed.data.reporting > 0;
    if (!ui.feed.data.best[ui.metric].id[0]) ui.detail = false;
    dirty = true;
  }
  pollTouch();
  if (ui.automatic && !ui.detail && !net::inSetup() && ui.feed.data.reporting &&
      millis()-changed >= 30000) {
    for (int i=1;i<=buoy::Count;++i) {
      int next = (ui.metric+i)%buoy::Count;
      if (ui.feed.data.best[next].id[0]) {
        Touch::select(ui,next);
        changed = millis();
        dirty = true;
        break;
      }
    }
  }
  render();
#if BUOYWATCH_DEVELOPER
  workshop::tick(ui, frame, touchReady);
#endif
  static uint32_t lastLog = 0;
  if (millis()-lastLog >= 15000) {
    lastLog=millis();
    Serial.printf("[BuoyWatch] uptime=%lus WiFi=%s NOAA=%s buoys=%d waves=%d heap=%lu\n",
      (unsigned long)(lastLog/1000),ui.wifi,ui.feed.status,ui.feed.data.reporting,
      ui.feed.data.waveCount,(unsigned long)ESP.getFreeHeap());
  }
  delay(4);
}
} // namespace watch

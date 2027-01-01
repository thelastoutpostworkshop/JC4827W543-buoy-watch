#include "Watch.h"
#include "Speaker.h"
#include "AlertAudio.h"
#include "Dashboard.h"
#include "Screen.h"
#include "WifiSetup.h"
#include "Touch.h"
#if BUOYWATCH_DEVELOPER
#include "Workshop.h"
#endif
#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#if BUOYWATCH_RESISTIVE
#include "ResistiveTouch.h"
#else
#include <TAMC_GT911.h>
#include <Wire.h>
#endif
#include <WiFi.h>
#include <Preferences.h>
#include <atomic>
#include <esp_app_desc.h>
#include <new>

namespace watch {
namespace {
constexpr int backlight = 1;
Arduino_ESP32QSPI bus(45, 47, 21, 48, 40, 39);
Arduino_NV3041A lcd(&bus, GFX_NOT_DEFINED, 0, true);
#if !BUOYWATCH_RESISTIVE
TAMC_GT911 panel(8, 4, 3, 38, screen::width, screen::height);
#endif
screen::View ui{};
Stations *stations;
extras::Result media{};
bool pwm;
uint16_t *frame,*previousCard;
bool touchReady, ready, dirty = true;
uint32_t changed, lastFrame, lastMedia;
bool manualInput;
Touch touch;
struct Sample { uint32_t at; uint8_t report[6]; };
QueueHandle_t samples;
std::atomic<unsigned> touchErrors{0}, longestPoll{0};
uint32_t longestLoop, lastLoop, longestRender;

buoy::Logbook logbook;
buoy::Daily *daily;
AlertAudio alertAudio;
uint32_t activity,logChanged,photoStarted;
bool saveLog;
char build[sizeof(BUOYWATCH_VERSION)+11];

void updateLight() {
  static int last=-1;
  int level=ui.asleep?0:screen::dimmed(ui.utc,ui.options)?12:51*(ui.options.brightness+1);
  if(last==level) return;
  if(pwm) ledcWrite(backlight,level);
  else digitalWrite(backlight,level?HIGH:LOW);
  last=level;
}

void evaluate() {
  ui.reindex();
  // Keep watching the previous limits while the user edits the new ones.
  Options limits=ui.options;
  if(ui.page==screen::Page::Alerts)
    memcpy(limits.levels,logbook.levels,sizeof(limits.levels));
  if(!ui.feed.cached && ui.utc>=1704067200UL &&
     logbook.observe(*stations,ui.area,limits,ui.utc)) {
    saveLog=true;
    logChanged=millis();
  }
}

void applySettings(bool save) {
  const auto &o=ui.options;
  updateLight();
  setCacheFavorites(o.saved,o.count,o.pinned);
  if(save) {
    evaluate();
    alertAudio.sync(logbook);
    companion::changed();
  }
  setRefreshMinutes(o.refreshMinutes());
  if (save) {
    Preferences store;
    ui.savingError=!store.begin("buoywatch",false) ||
      store.putBytes("settings-v7",&o,sizeof(o))!=sizeof(o);
    if(ui.savingError) Serial.println("[Settings] write failed");
  }
}

void requestMedia() {
  lastMedia=photoStarted=millis();
  ui.extra=nullptr;
  ui.photoX=0;
  extras::request(ui.id,ui.page==screen::Page::Photo);
  dirty=true;
}

#if !BUOYWATCH_RESISTIVE
bool readTouchReg(uint16_t address, uint8_t *data, size_t count) {
  Wire.beginTransmission(GT911_ADDR1);
  Wire.write(highByte(address));
  Wire.write(lowByte(address));
  if (Wire.endTransmission(false) || Wire.requestFrom(GT911_ADDR1,count) != count)
    return false;
  for (size_t i=0; i<count; ++i) data[i] = Wire.read();
  return true;
}

bool acknowledge() {
  Wire.beginTransmission(GT911_ADDR1);
  Wire.write(highByte(GT911_POINT_INFO));
  Wire.write(lowByte(GT911_POINT_INFO));
  Wire.write(uint8_t(0));
  return Wire.endTransmission()==0;
}

#endif

// This task owns the touch bus after startup, even during full LCD transfers.
// Both panels feed the same queue, with space reserved for releases.
void samplePanel(void *) {
  uint32_t last=millis();
  uint8_t previous[6]{};
#if !BUOYWATCH_RESISTIVE
  unsigned failures=0;
#endif
  for (;;) {
    delay(5);
    Sample s{millis(),{}};
    uint32_t gap=s.at-last;
    last=s.at;
    if (gap>longestPoll.load()) longestPoll=gap;
#if BUOYWATCH_RESISTIVE
    Resistive::read(s.report);
#else
    bool ok=readTouchReg(GT911_POINT_INFO,s.report,sizeof s.report);
    if (ok && (s.report[0]&0x80)) ok=acknowledge();
    if (!ok) {
      ++touchErrors;
      // Cancel, never infer a release from missing samples or failed reads.
      if (++failures!=3 || !(previous[0]&15)) continue;
      s.report[0]=0x82;
    } else {
      failures=0;
      if (!(s.report[0]&0x80)) continue;
    }
#endif
    int count=s.report[0]&15;
    bool motion=count==1 && (previous[0]&15)==1;
    if (motion && !memcmp(previous+2,s.report+2,4)) continue;
    if (motion && uxQueueSpacesAvailable(samples)<=3) continue;
    if (!count && !(previous[0]&15)) continue;
    memcpy(previous,s.report,sizeof previous);
    xQueueSend(samples,&s,portMAX_DELAY);
  }
}

void handleSample(const Sample &sample) {
  const auto prior=ui.page;
  const bool testing=prior==screen::Page::Settings && ui.settingsTab==screen::SettingsTab::Sound;
  const uint8_t oldVolume=ui.options.volume;
  const bool first=!touch.down && (sample.report[0]&15)==1;
  if(sample.report[0]&15) activity=sample.at;
  auto result=touch.update(sample.report,sample.at,ui,net::inSetup());
  if (first) {
    changed=sample.at;
    manualInput=true;
  }
  if (result == Touch::None) return;
  if(result==Touch::Replay || result==Touch::TestSound) speaker::play(ui.options.volume);
  else if(result==Touch::TestAlert) speaker::alert(1U<<ui.cue,ui.options.volume);
  else if((prior==screen::Page::AlertSound && prior!=ui.page) || result==Touch::Silence || (testing && (ui.page!=prior ||
          ui.settingsTab!=screen::SettingsTab::Sound || oldVolume!=ui.options.volume)))
    speaker::stop();
  if (result == Touch::Setup) net::requestSetup();
  if (result == Touch::Cancel) {
    net::cancelSetup();
    ui.menuMore=ui.slideShow=false;
    Touch::select(ui,ui.metric);
  }
  if (result == Touch::Save) applySettings(true);
  if(prior==screen::Page::Alerts && prior!=ui.page) {
    evaluate();
    alertAudio.sync(logbook);
  }
  if (result == Touch::Load) requestMedia();
  changed=sample.at;
  manualInput=true;
  dirty = true;
#if BUOYWATCH_DEVELOPER
  if (Serial && Serial.availableForWrite()>=88 && (first || !touch.down))
    Serial.printf("[Touch] action=%d page=%d pending=%lums\n",int(result),int(ui.page),
                  (unsigned long)(millis()-sample.at));
#endif
}

void render() {
  static int lastMetric=-1,direction=0;
  static uint32_t slideStarted;
  if(ui.asleep) return;
  if(ui.page==screen::Page::Intro) {
    if(!dirty && (ui.options.reducedMotion || millis()-lastFrame<42)) return;
    lastFrame=ui.animMs=millis();
    lastMetric=-1;
    direction=0;
    screen::draw(ui);
    lcd.draw16bitRGBBitmap(0,0,frame,screen::width,screen::height);
    longestRender=max(longestRender,uint32_t(millis()-lastFrame));
    dirty=false;
    return;
  }
  const bool home=ui.page==screen::Page::Home;
  if(!net::inSetup() && !touch.down && !ui.options.reducedMotion &&
      ((ui.page==screen::Page::Map && millis()-lastFrame>=650) ||
       (ui.page==screen::Page::Compass && millis()-lastFrame>=120))) dirty=true;
  if(!net::inSetup() && !touch.down && !ui.options.reducedMotion && millis()-lastFrame>=100) {
    if(ui.page==screen::Page::Globe && !ui.globe.paused) {
      ui.globe.advance(millis());
      dirty=true;
    }
    if(ui.page==screen::Page::Cinema) dirty=true;
  }
  bool showSea=!net::inSetup() && (home || ui.page==screen::Page::Scene);
  if ((manualInput || ui.options.reducedMotion) && direction) {direction=0;dirty=true;}
  if (!dirty && (!showSea || ui.options.reducedMotion || touch.down ||
                 millis()-lastFrame < (direction?24:65))) return;
  lastFrame = millis();
  const int metric=home && showSea ? ui.metric : -1;
  ui.animMs=lastFrame;
  if (metric<0 || manualInput || ui.options.reducedMotion) direction=0;
  else if (lastMetric>=0 && lastMetric!=metric && previousCard) {
    memcpy(previousCard,frame+screen::cardTop*screen::width,screen::cardPixels*sizeof(*frame));
    direction=(metric-lastMetric+buoy::Count)%buoy::Count<=buoy::Count/2?1:-1;
    slideStarted=lastFrame;
  }
  lastMetric=metric;
  const bool redraw=dirty || direction;
  if (redraw) {
    if (net::inSetup()) screen::setupPage(net::setupName(),net::setupPassword(),net::setupHint());
    else screen::draw(ui);
  }
  if (direction) {
    const unsigned elapsed=lastFrame-slideStarted;
    if (elapsed>=210) direction=0;
    else {
      float t=elapsed/210.f;
      screen::slide(previousCard,direction*int(screen::width*t*t*(3-2*t)));
    }
  }
  if (showSea) screen::animate(ui,lastFrame/1000.f);
  int first = dirty ? 0 : redraw ? screen::cardTop : home ? screen::seaTop : 40;
  int last = dirty ? screen::height : home ? screen::seaBottom : 220;
  lcd.draw16bitRGBBitmap(0,first,frame+first*screen::width,screen::width,last-first);
  longestRender=max(longestRender,uint32_t(millis()-lastFrame));
  dirty = false;
}
} // namespace

void begin() {
  Serial.begin(115200);
  // HWCDC retries up to 20 times. A plugged-in host with a closed monitor
  // must not stall touch processing for seconds when its TX buffer fills.
#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE
  Serial.setTxTimeoutMs(1);
#endif
  pinMode(backlight,OUTPUT);
  digitalWrite(backlight,LOW);
  delay(400);
  Serial.printf("[BuoyWatch] boot %s, PSRAM %lu bytes\n",BUOYWATCH_VERSION,(unsigned long)ESP.getPsramSize());
  if (!lcd.begin(32000000)) { Serial.println("[LCD] init failed"); return; }
  lcd.fillScreen(0);
  digitalWrite(backlight,HIGH);
  frame = static_cast<uint16_t *>(ps_malloc(screen::width*screen::height*2));
  stations=static_cast<Stations *>(ps_malloc(sizeof(Stations)));
  if (!frame || !stations || !startFeed()) {
    lcd.setTextSize(2);
    lcd.println("Enable OPI PSRAM and restart");
    Serial.println("[BuoyWatch] allocation failed");
    return;
  }
  ui.stations=new(stations) Stations;
  ui.log=&logbook;
  if(void *p=ps_malloc(sizeof(buoy::Daily))) ui.daily=daily=new(p) buoy::Daily;
  char hash[11]{};
  esp_app_get_elf_sha256(hash,sizeof(hash));
  snprintf(build,sizeof(build),"%s %s",BUOYWATCH_VERSION,hash);
  ui.firmware=build;
  previousCard=static_cast<uint16_t *>(ps_malloc(screen::cardPixels*sizeof(*frame)));
  {
    Preferences saved;
    if (saved.begin("buoywatch",false)) {
      uint8_t record[sizeof(Options)];
      // Retain existing settings and favorites when upgrading older records.
      for (const char *key: {"settings-v7","settings-v6","settings-v5","settings-v4","settings-v3","settings-v2","settings-v1"}) {
        if (!saved.isKey(key)) continue;
        const size_t length=saved.getBytes(key,record,sizeof(record));
        if (ui.options.restore(record,length)) break;
      }
      if(saved.isKey("log-v1") && (saved.getBytes("log-v1",&logbook,sizeof(logbook))!=sizeof(logbook)
                                  || !logbook.valid())) logbook=buoy::Logbook{};
    }
    ui.metric=ui.options.startMetric;
  }
  pwm=ledcAttach(backlight,5000,8);
  applySettings(false);
  screen::begin(frame);
#if BUOYWATCH_RESISTIVE
  touchReady=Resistive::begin(lcd);
#else
  Wire.setBufferSize(256);
  panel.begin(GT911_ADDR1);
  Wire.setClock(400000);
  Wire.setTimeOut(15);
  uint8_t id[4]{};
  for (int i=0;i<4 && !touchReady;++i) {
    touchReady=readTouchReg(GT911_PRODUCT_ID,id,sizeof id) && !memcmp(id,"911",3);
    if (!touchReady) delay(10);
  }
#endif
  if (touchReady) {
    samples=xQueueCreate(32,sizeof(Sample));
    touchReady=samples && xTaskCreatePinnedToCore(samplePanel,screen::touchController,4096,nullptr,2,nullptr,1)==pdPASS;
  }
  Serial.printf("[LCD] NV3041A initialized, %s %s\n",screen::touchController,touchReady?"ready":"unavailable");
  ui.touchReady=touchReady;
  speaker::begin();
  ui.speakerReady=speaker::available();
  net::begin();
  companion::begin();
  changed=activity=millis();
  if(ui.options.intro) {
    ui.startIntro(changed);
    speaker::play(ui.options.volume);
  }
  ready = true;
}

void tick() {
  if (!ready) { delay(500); return; }
  uint32_t loopTime=millis();
  if (lastLoop) longestLoop=max(longestLoop,uint32_t(loopTime-lastLoop));
  lastLoop=loopTime;
  manualInput=false;
  Sample s;
  while (touchReady && xQueueReceive(samples,&s,0)==pdTRUE) handleSample(s);
  if(ui.finishIntro(millis())) {
    changed=activity=millis();
    dirty=true;
  }
  bool playing=speaker::playing();
  if(playing!=ui.playing) {
    ui.playing=playing;
    if(ui.page==screen::Page::AlertSound ||
       (ui.page==screen::Page::Settings && ui.settingsTab==screen::SettingsTab::Sound)) dirty=true;
  }
  net::tick();
  const char *hint = net::setupHint();
  bool online = WiFi.status() == WL_CONNECTED;
  static bool wasSetup = false;
  using screen::Page;
  if(net::inSetup() || !touchReady) {
    activity=millis();
    ui.asleep=false;
  }
  if(!touch.down && ui.options.sleep && millis()-activity>=ui.options.sleepSeconds()*1000UL)
    ui.asleep=true;
  if (hint != ui.wifi || online != ui.online || wasSetup != net::inSetup()) {
    wasSetup = net::inSetup();
    ui.wifi = hint;
    ui.online = online;
    dirty = true;
    Serial.printf("[WiFi] %s\n",hint);
  }
  const uint32_t now=time(nullptr);
  if (ui.page==screen::Page::Settings && ui.settingsTab==screen::SettingsTab::Time &&
      !net::inSetup() && now/60!=ui.utc/60) dirty=true;
  if(now/60!=ui.utc/60 && ui.page==Page::Home && ui.feed.cached) dirty=true;
  ui.utc=now;
  updateLight();
  if(!ui.asleep && !net::inSetup() && (ui.page==Page::Device || ui.page==Page::Network) &&
      (dirty || millis()-lastFrame>=1000)) {
    ui.rssi=online?WiFi.RSSI():0;
    ui.heap=ESP.getFreeHeap();
    ui.psram=ESP.getFreePsram();
    ui.touchErrors=touchErrors.load();
    dirty=true;
  }
  static bool retryLog=false;
  if(saveLog && millis()-logChanged>=(retryLog?60000U:2500U) && !touch.down) {
    Preferences saved;
    saveLog=!saved.begin("buoywatch",false) ||
            saved.putBytes("log-v1",&logbook,sizeof(logbook))!=sizeof(logbook);
    retryLog=saveLog;
    if(saveLog) {
      Serial.println("[Records] NVS write failed");
      logChanged=millis();
    }
  }
  if (readFeed(ui.feed,*stations)) {
    if(daily) daily->observe(*stations,ui.feed,logbook,ui.utc);
    evaluate();
    const auto mask=alertAudio.update(ui.feed,*stations,ui.area,logbook,ui.options,ui.utc,
                                      screen::localHour(ui.utc,ui.options));
    if(mask && online && !net::inSetup()) speaker::alert(mask,ui.options.volume);
    companion::changed();
    if((ui.page==Page::StormWatch && ui.offset>=ui.area.watchCount) ||
       (ui.page==Page::Cyclones && ui.offset>=stations->cyclones.count)) ui.offset=0;
    static bool hadData = false;
    if (!hadData && ui.feed.data.reporting) changed = millis();
    hadData = ui.feed.data.reporting > 0;
    if ((ui.page==screen::Page::Top || ui.page==screen::Page::Cams ||
         ui.page==screen::Page::Saved) && ui.offset>=ui.listSize()) ui.offset=0;
    dirty = true;
  }
  if(companion::tick(ui,net::inSetup())) dirty=true;
  const bool received=extras::read(media);
  if (received) {
    ui.extra=&media;
    if(ui.loaded()) photoStarted=millis();
    ui.photoX=0;
    dirty=true;
  }
  if(ui.page==Page::Photo && ui.slideShow && !ui.asleep && !touch.down &&
      !net::inSetup() && online && stations->cameras.count) {
    const uint32_t elapsed=millis()-photoStarted;
    const bool loaded=ui.loaded() && media.status!=extras::Status::Loading;
    const bool picture=loaded && media.status==extras::Status::Ready && media.pixels;
    if(elapsed>=(picture?20000UL:loaded?5000UL:60000UL)) {
      ui.slideIndex=(ui.slideIndex+1)%stations->cameras.count;
      Touch::point(ui,stations->cameras.ids[ui.slideIndex]);
      requestMedia();
    } else if(picture && !ui.options.reducedMotion && millis()-lastFrame>=140 &&
              media.width>480 && elapsed>=1000 && elapsed<=19000) {
      ui.photoX=(media.width-480)*(elapsed-1000)/18000;
      dirty=true;
    }
  }
  if ((ui.page==screen::Page::Trend || ui.page==screen::Page::Photo) &&
      !ui.asleep && !net::inSetup() && ui.online && millis()-lastMedia>=ui.options.refreshMinutes()*60000UL)
    requestMedia();
  if (!touch.down && ui.options.automatic && (ui.page==Page::Home || ui.page==Page::Cinema) && !net::inSetup() &&
      ui.feed.data.reporting && millis()-changed>=ui.options.rotateSeconds()*1000UL) {
    ui.advance();
    changed=millis();
    dirty=true;
  }
  render();
#if BUOYWATCH_DEVELOPER
  workshop::tick(ui, frame, touchReady,received);
#endif
  static uint32_t lastLog = 0;
  if (millis()-lastLog >= 15000) {
    lastLog=millis();
    if (Serial && Serial.availableForWrite()>=110)
      Serial.printf("[Touch] max poll=%ums loop=%lums draw=%lums errors=%u setup=%d\n",
        longestPoll.load(),(unsigned long)longestLoop,(unsigned long)longestRender,
        touchErrors.load(),int(net::inSetup()));
    longestLoop=longestRender=0;
    longestPoll=0;
    if(ui.dashboardUrl[0]) Serial.printf("[Dashboard] %s QR=%d\n",ui.dashboardUrl,ui.qrSize);
    Serial.printf("[Watch] build=%s cached=%u NHC=%d fetched=%lu log=%d\n",ui.firmware,
                  unsigned(ui.feed.cached),stations->cyclones.count,(unsigned long)stations->cyclones.fetched,
                  int(logbook.count));
    Serial.printf("[BuoyWatch] uptime=%lus WiFi=%s NOAA=%s buoys=%d waves=%d cams=%d heap=%lu PSRAM=%lu\n",
      (unsigned long)(lastLog/1000),ui.wifi,ui.feed.status,ui.feed.data.reporting,
      ui.feed.data.waveCount,stations->cameras.count,(unsigned long)ESP.getFreeHeap(),
      (unsigned long)ESP.getFreePsram());
  }
  delay(1);
}
} // namespace watch

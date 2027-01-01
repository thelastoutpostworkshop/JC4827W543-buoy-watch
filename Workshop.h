#pragma once
#include "TouchCheck.h"
#include <Arduino.h>
#include <cJSON.h>
#include <esp_app_desc.h>
#include <esp_random.h>

namespace workshop {
// The optional online part uses the same queue as normal taps. Run it only
// from the dashboard and yield immediately if the user opens another view.
struct TouchSession {
  TouchCheck test{};
  char requestId[37]{};
  uint16_t *scratch=nullptr;
  uint32_t started=0;
  int panorama=0, points=0;
  bool online=false;

  void finish(const screen::View &ui,bool detected) {
    bool pass=test.checks && !test.failures;
#if BUOYWATCH_RESISTIVE
    // The SPI library has no controller ID check.
    const char *panelMetric="xpt2046_initialized";
#else
    const char *panelMetric="gt911_detected";
#endif
    Serial.printf(R"({"amw":1,"id":"%s","status":"%s","metrics":{"checks":%u,"failures":%u,"live_wave":%s,"%s":%s,"buoys":%d,"cameras":%d,"panorama_width":%d,"history_points":%d,"globe_render_us":%lu}})" "\n",
                  requestId,pass?"passed":"failed",test.checks,test.failures,
                  test.live?"true":"false",panelMetric,detected?"true":"false",ui.feed.data.reporting,
                  ui.stations->cameras.count,panorama,points,(unsigned long)test.globeRenderUs);
    free(scratch);
    scratch=nullptr;
    online=false;
  }

  void start(const char *id,bool liveMedia,const screen::View &ui,uint16_t *frame,bool detected) {
    strcpy(requestId,id);
    panorama=points=0;
    scratch=static_cast<uint16_t *>(ps_malloc(screen::width*screen::height*2));
    test.run(ui,scratch);
    screen::begin(frame);
    if (liveMedia && scratch) {
      test.v=ui;
      test.v.page=screen::Page::Cams;
      test.v.offset=0;
      test.expect(ui.page==screen::Page::Home && ui.online && test.v.listSize()>0 &&
                  test.tap(200,58)==Touch::Load && test.v.page==screen::Page::Photo);
      if (!test.failures) {
        online=true;
        started=millis();
        extras::request(test.v.id,true);
        return;
      }
    }
    finish(ui,detected);
  }

  void advance(const screen::View &ui,uint16_t *frame,bool detected,bool received) {
    if (!online) return;
    if (ui.page!=screen::Page::Home || millis()-started>115000) {
      test.expect(false);
      finish(ui,detected);
      return;
    }
    if (!received) return;
    auto &v=test.v;
    v.utc=ui.utc;
    v.extra=ui.extra;
    const bool ok=v.loaded() && v.extra->status==extras::Status::Ready;
    screen::begin(scratch);
    screen::draw(v);
    if (v.page==screen::Page::Photo) {
      if (ok && v.extra->pixels) panorama=v.extra->width;
      test.expect(panorama>480);
      if (panorama>480) {
        test.swipe(345,80);
        screen::draw(v);
        test.expect(v.photoX>0 && scratch[40*480]==v.extra->pixels[v.photoX]);
      }
      screen::begin(frame);
      v.page=screen::Page::Station;
      test.expect(test.tap(170,245)==Touch::Load && v.page==screen::Page::Trend);
      extras::request(v.id,false);
      return;
    }
    if (ok) points=v.extra->history.count;
    test.expect(points>0);
    for (int i=0;i<4;++i) {
      test.expect(test.tap(60+120*i,250)==Touch::Repaint && v.graph==i);
      screen::draw(v);
    }
    screen::begin(frame);
    finish(ui,detected);
  }
};
static TouchSession session;

inline void request(const char *line, const screen::View &ui, uint16_t *frame, bool detected) {
  auto *root=cJSON_ParseWithOpts(line,nullptr,true);
  if (!root) return;
  auto field=[root](const char *key) { return cJSON_GetObjectItemCaseSensitive(root,key); };
  const char *id=cJSON_GetStringValue(field("id"));
  const char *cmd=cJSON_GetStringValue(field("command"));
  const char *name=cJSON_GetStringValue(field("name"));
  if (id && strlen(id)==36 && strspn(id,"0123456789abcdef-")==36 &&
      cJSON_GetNumberValue(field("amw"))==1 && cmd && !strcmp(cmd,"test")) {
    const auto *params=field("params");
    const auto *media=cJSON_GetObjectItemCaseSensitive(params,"liveMedia");
    if (session.online) {
      Serial.printf(R"({"amw":1,"id":"%s","status":"failed","message":"Test in progress"})" "\n",id);
    } else if (name && !strcmp(name,"touch") && cJSON_IsObject(params) &&
               (cJSON_GetArraySize(params)==0 || (cJSON_GetArraySize(params)==1 && cJSON_IsBool(media)))) {
      session.start(id,cJSON_IsTrue(media),ui,frame,detected);
    } else {
      Serial.printf(R"({"amw":1,"id":"%s","status":"failed","message":"Expected touch with optional liveMedia boolean"})" "\n",id);
    }
  }
  cJSON_Delete(root);
}

inline void tick(const screen::View &ui, uint16_t *frame, bool detected,bool received) {
  // Identify the complete linked firmware even when this file was cached.
  static char build[21]="dev-";
  static uint32_t boot=esp_random();
  static uint32_t announced;
  static char line[1536];
  static size_t used;
  static bool tooLong;
  session.advance(ui,frame,detected,received);
  if (!Serial) return;
  // Give the first NOAA sync time to finish after USB-triggered resets.
  if (millis()<20000 && (!ui.stations || !ui.stations->cameras.count)) return;
  if (millis()-announced>=1000 && Serial.availableForWrite()>=144) {
    if (!build[4]) esp_app_get_elf_sha256(build+4,sizeof(build)-4);
    Serial.printf(R"({"amw":1,"type":"ready","firmware":"buoy-watch","build":"%s","boot":"%08lx","tests":["touch"]})" "\n",
                  build,(unsigned long)boot);
    announced=millis();
  }
  for (int i=0; i<256 && Serial.available(); ++i) {
    int c=Serial.read();
    if (c=='\n') {
      line[used]=0;
      if (used && !tooLong) request(line,ui,frame,detected);
      tooLong=false;
      used=0;
    } else if (c!='\r') {
      if (c>0 && used<sizeof(line)-1) line[used++]=char(c);
      else tooLong=true;
    }
  }
}
} // namespace workshop

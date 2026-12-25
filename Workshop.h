#pragma once
#include "TouchCheck.h"
#include <Arduino.h>
#include <cJSON.h>
#include <esp_app_desc.h>
#include <esp_random.h>

namespace workshop {
inline void request(const char *line, const screen::View &ui, uint16_t *frame, bool detected) {
  auto *root=cJSON_ParseWithOpts(line,nullptr,true);
  if (!root) return;
  auto field=[root](const char *key) { return cJSON_GetObjectItemCaseSensitive(root,key); };
  const char *id=cJSON_GetStringValue(field("id"));
  const char *cmd=cJSON_GetStringValue(field("command"));
  const char *name=cJSON_GetStringValue(field("name"));
  if (id && strlen(id)==36 && strspn(id,"0123456789abcdef-")==36 &&
      cJSON_GetNumberValue(field("amw"))==1 && cmd && !strcmp(cmd,"test")) {
    if (name && !strcmp(name,"touch") && cJSON_IsObject(field("params")) &&
        cJSON_GetArraySize(field("params"))==0) {
      auto *scratch=static_cast<uint16_t *>(ps_malloc(screen::width*screen::height*2));
      TouchCheck test{};
      if (scratch) {
        test.run(ui,scratch);
        screen::begin(frame);
        free(scratch);
      }
      const bool pass=test.checks>0 && !test.failures;
      Serial.printf(R"({"amw":1,"id":"%s","status":"%s","metrics":{"checks":%u,"failures":%u,"live_wave":%s,"gt911_detected":%s,"buoys":%d}})" "\n",
                    id,pass?"passed":"failed",test.checks,test.failures,
                    test.live?"true":"false",detected?"true":"false",ui.feed.data.reporting);
    } else {
      Serial.printf(R"({"amw":1,"id":"%s","status":"failed","message":"Expected touch with no parameters"})" "\n",id);
    }
  }
  cJSON_Delete(root);
}

inline void tick(const screen::View &ui, uint16_t *frame, bool detected) {
  // Identify the complete linked firmware even when this file was cached.
  static char build[21]="dev-";
  static uint32_t boot=esp_random();
  static uint32_t announced;
  static char line[1536];
  static size_t used;
  static bool tooLong;
  if (!Serial) return;
  if (millis()-announced>=1000) {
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

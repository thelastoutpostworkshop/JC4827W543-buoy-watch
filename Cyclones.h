#pragma once

#include "BuoyData.h"

namespace buoy {
struct Cyclone {
  char id[12], name[32], category[24];
  float lat, lon, wind; // m/s, converted from NHC knots
  uint32_t timestamp;   // advisory time in UTC, zero if unavailable
};
struct Cyclones {
  uint32_t fetched;     // zero until the first successful response
  bool fault;           // retain the last successful list on a later failure
  int count;
  Cyclone rows[16];
};
} // namespace buoy

// The ESP32 core includes cJSON. Portable preview builds only need the types.
#if defined(ARDUINO) || defined(BUOY_TEST_CJSON)
#include <cJSON.h>
namespace buoy {
namespace nhc {
inline const char *description(const char *code, float knots) {
  if (!code || !*code) return "Cyclone";
  if (!strcmp(code,"HU")) {
    // Saffir-Simpson sustained-wind thresholds in knots.
    if (knots >= 137) return "Hurricane Cat 5";
    if (knots >= 113) return "Hurricane Cat 4";
    if (knots >= 96) return "Hurricane Cat 3";
    if (knots >= 83) return "Hurricane Cat 2";
    if (knots >= 64) return "Hurricane Cat 1";
    return "Hurricane";
  }
  if (!strcmp(code,"TD")) return "Tropical depression";
  if (!strcmp(code,"TS")) return "Tropical storm";
  if (!strcmp(code,"STD") || !strcmp(code,"SD")) return "Subtropical depression";
  if (!strcmp(code,"STS") || !strcmp(code,"SS")) return "Subtropical storm";
  if (!strcmp(code,"PTC")) return "Post-tropical cyclone";
  if (!strcmp(code,"PC")) return "Potential cyclone";
  if (!strcmp(code,"TY")) return "Typhoon";
  return code;
}
inline uint32_t timestamp(const char *s) {
  // NHC ISO 8601 UTC, e.g. 2023-08-22T03:00:00.000Z.
  if (!s || strlen(s)<20 || s[4]!='-' || s[7]!='-' || s[10]!='T' ||
      s[13]!=':' || s[16]!=':' || s[strlen(s)-1]!='Z') return 0;
  char date[18];
  memcpy(date,s,16);
  date[4]=date[7]=date[10]=date[13]=date[16]=' ';
  date[17]=0;
  const char *p=date;
  return detail::utc(p);
}
inline float number(const cJSON *value,float lo,float hi) {
  if (cJSON_IsString(value)) return detail::number(value->valuestring,lo,hi);
  if (!cJSON_IsNumber(value)) return NAN;
  double n=value->valuedouble;
  return n>=lo && n<=hi ? float(n) : NAN;
}
inline float coordinate(const cJSON *value,const cJSON *text,float limit) {
  float n=number(value,-limit,limit);
  if (!isnan(n) || !cJSON_IsString(text)) return n;
  const char *s=text->valuestring;
  char *end;
  n=strtof(s,&end);
  if (end==s || !*end || end[1] || !(n>=0 && n<=limit)) return NAN;
  if (*end==(limit==90?'N':'E')) return n;
  if (*end==(limit==90?'S':'W')) return -n;
  return NAN;
}
template<size_t N>
inline void copy(char (&out)[N],const char *s) {
  size_t n=strlen(s);
  if (n>=N) n=N-1;
  memcpy(out,s,n);
  out[n]=0;
}
inline bool parse(const cJSON *item,Cyclone &r) {
  auto field=[item](const char *key) { return cJSON_GetObjectItemCaseSensitive(item,key); };
  const char *id=cJSON_GetStringValue(field("id"));
  if (!id || strlen(id)!=8 || strspn(id+2,"0123456789")!=6) return false;
  copy(r.id,id);
  detail::normalize(r.id);
  if (strncmp(r.id,"AL",2) && strncmp(r.id,"EP",2) && strncmp(r.id,"CP",2)) return false;
  const char *name=cJSON_GetStringValue(field("name"));
  copy(r.name,name && *name ? name : r.id);
  r.lat=coordinate(field("latitudeNumeric"),field("latitude"),90);
  r.lon=coordinate(field("longitudeNumeric"),field("longitude"),180);
  if (isnan(r.lat) || isnan(r.lon)) return false;
  float knots=number(field("intensity"),0,250);
  r.wind=knots*(1852.f/3600.f);
  copy(r.category,description(cJSON_GetStringValue(field("classification")),knots));
  r.timestamp=timestamp(cJSON_GetStringValue(field("lastUpdate")));
  return true;
}
} // namespace nhc

// Only an explicit, valid empty array clears the current storm list.
inline bool updateCyclones(Cyclones &out,const char *file,uint32_t now) {
  out.fault=true;
  if (!file || !now) return false;
  cJSON *root=cJSON_ParseWithOpts(file,nullptr,true);
  if (!root) return false;
  auto *storms=cJSON_GetObjectItemCaseSensitive(root,"activeStorms");
  Cyclones update{};
  bool ok=cJSON_IsArray(storms);
  const cJSON *item;
  cJSON_ArrayForEach(item,storms) {
    if (update.count>=16 || !nhc::parse(item,update.rows[update.count])) {
      ok=false;
      break;
    }
    ++update.count;
  }
  cJSON_Delete(root);
  if (!ok) return false;
  update.fetched=now;
  out=update;
  return true;
}
} // namespace buoy
#endif

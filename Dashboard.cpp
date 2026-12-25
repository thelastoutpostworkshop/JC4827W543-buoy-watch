#include "Dashboard.h"
#include "DashboardData.h"
#include "DashboardUI.h"
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <qrcode.h>
#include <atomic>
#include <new>

namespace companion {
namespace {
Snapshot *published,*copy;
constexpr size_t jsonSize=384*1024;
char *json;
SemaphoreHandle_t lock;
std::atomic<uint32_t> wanted{0},running{0};
bool ready=false,needsCopy=true;
int size=0;
uint8_t qr[37*37]{};

void qrCallback(esp_qrcode_handle_t code) {
  size=esp_qrcode_get_size(code);
  if(size<21 || size>37) {size=0;return;}
  for(int y=0;y<size;++y) for(int x=0;x<size;++x)
    qr[y*size+x]=esp_qrcode_get_module(code,x,y);
}

void serve(void *) {
  for(;;) {
    uint32_t address=wanted.load();
    if(!address) {delay(150);continue;}
    WebServer http(IPAddress(address),8080);
    auto allow=[&]() {
      if(wanted.load()!=address) {http.send(503,"text/plain","Unavailable");return false;}
      http.sendHeader("Cache-Control","no-store");
      http.sendHeader("X-Content-Type-Options","nosniff");
      http.sendHeader("Referrer-Policy","no-referrer");
      http.sendHeader("Content-Security-Policy","default-src 'none'; connect-src 'self'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; frame-ancestors 'none'");
      return true;
    };
    http.on("/",HTTP_GET,[&](){
      if(allow()) http.send_P(200,"text/html; charset=utf-8",dashboardHtml);
    });
    http.on("/data",HTTP_GET,[&](){
      if(!allow()) return;
      xSemaphoreTake(lock,portMAX_DELAY);
      memcpy(copy,published,offsetof(Snapshot,rows)+published->count*sizeof(buoy::Reading));
      xSemaphoreGive(lock);
      Json writer(json,jsonSize);
      if(writer.encode(*copy)) http.send_P(200,"application/json",json,size_t(writer.p-json));
      else http.send(503,"text/plain","Data too large");
    });
    http.onNotFound([&](){http.send(404,"text/plain","Not found");});
    http.begin();
    running=address;
    while(wanted.load()==address) {http.handleClient();delay(5);}
    running=0;
    http.stop();
  }
}
} // namespace

void begin() {
  published=static_cast<Snapshot*>(ps_malloc(sizeof(Snapshot)));
  copy=static_cast<Snapshot*>(ps_malloc(sizeof(Snapshot)));
  json=static_cast<char*>(ps_malloc(jsonSize));
  lock=xSemaphoreCreateMutex();
  if(published && copy && lock && json) {
    new(published) Snapshot{};
    new(copy) Snapshot{};
    ready=xTaskCreatePinnedToCore(serve,"BuoyWeb",10240,nullptr,1,nullptr,0)==pdPASS;
  }
  if(!ready) Serial.println("[Dashboard] allocation failed");
}
void changed() {needsCopy=true;}
bool tick(screen::View &v,bool portal) {
  if(!ready) {v.webError=true;return false;}
  static uint32_t check=0,shown=0;
  const bool enabled=v.online && v.options.web && !portal;
  if(enabled && needsCopy && xSemaphoreTake(lock,0)) {
    published->assign(*v.stations,v.feed,v.options,v.daily);
    xSemaphoreGive(lock);
    needsCopy=false;
  }
  if(!enabled) {wanted=0;check=0;}
  else if(!check || millis()-check>=2000) {
    check=millis();
    wanted=uint32_t(WiFi.localIP());
  }
  const uint32_t bound=running.load();
  uint32_t ip=enabled && wanted.load()==bound?bound:0;
  if(ip==shown) return false;
  shown=ip;
  v.dashboardUrl[0]=0;v.qrSize=0;
  if(ip) {
    snprintf(v.dashboardUrl,sizeof(v.dashboardUrl),"http://%s:8080/",IPAddress(ip).toString().c_str());
    esp_qrcode_config_t cfg={qrCallback,5,ESP_QRCODE_ECC_MED};
    if(esp_qrcode_generate(&cfg,v.dashboardUrl)==ESP_OK) {
      v.qr=qr;v.qrSize=size;
    }
    Serial.printf("[Dashboard] %s QR=%d\n",v.dashboardUrl,v.qrSize);
  }
  return true;
}
} // namespace companion

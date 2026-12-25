#include "Feed.h"
#include "Extras.h"
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <esp_heap_caps.h>
#include <new>
#include <atomic>

// Read the complete response before touching the current station list or history.
// ESP-IDF decodes chunked transfers and checks the server against its CA bundle.
bool fetchFile(const char *url, char *buffer, int capacity, int &bytes) {
  bytes=0;
  const int maxFile=capacity-1;
  esp_http_client_config_t cfg{};
  cfg.url = url;
  cfg.crt_bundle_attach = esp_crt_bundle_attach;
  cfg.timeout_ms = 12000;
  cfg.buffer_size = 4096;
  cfg.user_agent = "BuoyWatch/0.3 (ESP32)";
  auto client = esp_http_client_init(&cfg);
  if (!client) return false;
  int n = 0, status = 0;
  bool success = false;
  auto err = esp_http_client_open(client, 0);
  if (err == ESP_OK) {
    int64_t expected = esp_http_client_fetch_headers(client);
    status = esp_http_client_get_status_code(client);
    const uint32_t started = millis();
    if (status == 200 && expected < maxFile) {
      while (n < maxFile && millis() - started < 45000) {
        int got = esp_http_client_read(client, buffer + n, min(4096, maxFile - n));
        if (got <= 0) break;
        n += got;
        if (esp_http_client_is_complete_data_received(client)) break;
      }
      success = n > 0 && n < maxFile && esp_http_client_is_complete_data_received(client);
      buffer[n] = 0;
    }
    esp_http_client_close(client);
  }
  esp_http_client_cleanup(client);
  bytes=status==404 ? -404 : n;
  Serial.printf("[NOAA] %s HTTP %d, %d bytes, %s\n", url, status, n,
                success ? "complete" : (err == ESP_OK ? "incomplete" : esp_err_to_name(err)));
  return success;
}

namespace {
constexpr char stationsUrl[] = "https://www.ndbc.noaa.gov/activestations.xml";
constexpr char reportsUrl[] = "https://www.ndbc.noaa.gov/data/latest_obs/latest_obs.txt";
constexpr char camerasUrl[] = "https://www.ndbc.noaa.gov/kml/buoycams_as_kml.php";
constexpr char cyclonesUrl[] = "https://www.nhc.noaa.gov/CurrentStorms.json";
constexpr int maxFile = 512 * 1024;
constexpr uint32_t retryAfter = 60000;
std::atomic<uint32_t> pollEvery{300000};
SemaphoreHandle_t lock;
bool pending;
Feed feed{},published{};
Stations *directory;
CameraList cameras{};
buoy::Cyclones cyclones{};
buoy::ObservationCache cache{};
uint32_t lastCacheAttempt;
char preferred[11][12]{};
buoy::Catalog *catalog;
buoy::History *history;
char *buffer;

bool download(const char *url) {
  int bytes;
  return fetchFile(url,buffer,maxFile+1,bytes);
}

template<class Parse>
int parseLines(Parse parse) {
  int matched = 0;
  char *next;
  for (char *p = buffer; p && *p; p = next) {
    next = strchr(p, '\n');
    if (next) *next++ = 0;
    if (parse(p)) ++matched;
  }
  return matched;
}

void publish(const char *status, bool fault = false) {
  feed.status = status;
  feed.fault = fault;
  xSemaphoreTake(lock,portMAX_DELAY);
  history->summarize(time(nullptr),feed.data,directory);
  // A cached directory always replaces an empty result in its entirety.
  // It never populates the live time series or contributes to live rankings.
  feed.cached=!directory->count && cache.restore(*directory,feed.data);
  if (feed.cached) feed.fetched=cache.fetched;
  directory->cameras=cameras;
  directory->cyclones=cyclones;
  published=feed;
  pending=true;
  xSemaphoreGive(lock);
}

void readCache() {
  Preferences saved;
  if (!saved.begin("buoywatch",true) || !saved.isKey("obs-v1")) return;
  if (saved.getBytesLength("obs-v1")==sizeof(cache) &&
      saved.getBytes("obs-v1",&cache,sizeof(cache))==sizeof(cache) && cache.valid()) {
    lastCacheAttempt=cache.fetched;
    Serial.printf("[Cache] restored %u buoy reports\n",unsigned(cache.count));
  } else {
    cache.version=0;
    Serial.println("[Cache] ignoring invalid saved reports");
  }
}

void cacheLiveReports() {
  if (feed.cached || !directory->count) return;
  char ids[11][12];
  xSemaphoreTake(lock,portMAX_DELAY);
  memcpy(ids,preferred,sizeof(ids));
  xSemaphoreGive(lock);
  // Keep the latest reports in RAM for outages. Limit flash writes even
  // across reboots, and leave free NVS space for Wi-Fi and other settings.
  cache.capture(*directory,feed.fetched,ids,11);
  if (!cache.valid()) return;
  if (feed.fetched>=lastCacheAttempt && feed.fetched-lastCacheAttempt<3U*3600U) return;
  lastCacheAttempt=feed.fetched;
  Preferences saved;
  if (!saved.begin("buoywatch",false) || saved.freeEntries()<150 ||
      saved.putBytes("obs-v1",&cache,sizeof(cache))!=sizeof(cache))
    Serial.println("[Cache] NVS unavailable or low space, retaining reports in RAM");
}

bool loadCatalog() {
  if (!download(stationsUrl) || !strstr(buffer, "</stations>")) return false;
  auto *temp = static_cast<buoy::Catalog *>(ps_malloc(sizeof(buoy::Catalog)));
  if (!temp) return false;
  new (temp) buoy::Catalog();
  parseLines([temp](const char *line) { return temp->addLine(line); });
  Serial.printf("[NOAA] %u buoy stations\n", temp->size());
  if (temp->size() == 0) { free(temp); return false; }
  free(catalog);
  catalog = temp;
  return true;
}

bool refresh() {
  static uint32_t catalogTime = 0;
  if (!catalog || millis() - catalogTime >= 86400000UL) {
    publish("Loading buoy locations");
    if (loadCatalog()) catalogTime = millis();
    else if (!catalog) { publish("Station list unavailable", true); return false; }
  }
  publish("Reading observations");
  if (!download(reportsUrl) || strncmp(buffer, "#STN", 4)) {
    publish("Observation fetch failed", true);
    return false;
  }
  const uint32_t now = time(nullptr);
  int rows = parseLines([now](const char *line) { return history->addLine(line, *catalog, now); });
  if (!rows) { publish("No recent observations", true); return false; }
  feed.fetched = now;
  publish("Updated");
  cacheLiveReports();
  Serial.printf("[NOAA] %d reports, %d buoys, %d wave readings\n",
                rows, feed.data.reporting, feed.data.waveCount);
  return true;
}

void runFeed(void *) {
  uint32_t lastPoll = 0, lastSummary = 0, lastCamera = 0;
  uint32_t lastCyclone = 0;
  bool connected = false, first = true, retry = false, retryCameras = false;
  for (;;) {
    bool online = WiFi.status() == WL_CONNECTED;
    if (online && !connected) {
      configTime(0, 0, "pool.ntp.org", "time.cloudflare.com", "time.google.com");
      Serial.println("[WiFi] connected, synchronizing UTC");
      publish("Synchronizing UTC");
      first = true;
    }
    connected = online;
    if (online && time(nullptr) > 1704067200) {
      if (first || millis()-lastPoll >= (retry ? retryAfter : pollEvery.load())) {
        first=false;
        retry = !refresh();
        lastPoll = millis();
      }
      extras::service();
      if (feed.fetched && (!lastCamera || millis()-lastCamera>=(retryCameras ? retryAfter : 1800000UL))) {
        retryCameras=!download(camerasUrl) || !cameras.update(buffer);
        lastCamera=millis();
        publish(feed.status,feed.fault);
      }
      extras::service();
      if (!lastCyclone || millis()-lastCyclone >= (cyclones.fault ? 300000UL : 900000UL)) {
        int bytes;
        bool received=fetchFile(cyclonesUrl,buffer,96*1024,bytes);
        buoy::updateCyclones(cyclones,received ? buffer : nullptr,time(nullptr));
        lastCyclone=millis();
        Serial.printf("[NHC] %s, %d systems\n",cyclones.fault ? "unavailable" : "updated",cyclones.count);
        publish(feed.status,feed.fault);
      }
    }
    extras::service();
    // Expire old observations even when downloads or Wi-Fi fail.
    if (millis() - lastSummary >= 30000) {
      lastSummary = millis();
      publish(feed.status, feed.fault);
    }
    delay(150);
  }
}
} // namespace

bool startFeed() {
  lock = xSemaphoreCreateMutex();
  directory = static_cast<Stations *>(ps_malloc(sizeof(Stations)));
  history = static_cast<buoy::History *>(ps_malloc(sizeof(buoy::History)));
  buffer = static_cast<char *>(ps_malloc(maxFile + 1));
  if (!lock || !directory || !history || !buffer) return false;
  new (directory) Stations;
  extras::begin();
  new (history) buoy::History();
  readCache();
  publish("Waiting for Wi-Fi");
  return xTaskCreatePinnedToCore(runFeed, "NOAA", 18432, nullptr, 1, nullptr, 0) == pdPASS;
}

bool readFeed(Feed &out, Stations &stations) {
  if (!xSemaphoreTake(lock,0)) return false;
  bool updated=pending;
  if (updated) {
    out=published;
    stations=*directory;
    pending=false;
  }
  xSemaphoreGive(lock);
  return updated;
}

void setRefreshMinutes(unsigned minutes) {
  pollEvery.store(minutes*60000UL);
}

void setCacheFavorites(const char (*ids)[12],int count,const char *pinned) {
  if (!lock) return;
  xSemaphoreTake(lock,portMAX_DELAY);
  memset(preferred,0,sizeof(preferred));
  if (pinned) memcpy(preferred[0],pinned,strnlen(pinned,11));
  for (int i=0;ids && i<count && i<10;++i)
    memcpy(preferred[i+1],ids[i],strnlen(ids[i],11));
  xSemaphoreGive(lock);
}

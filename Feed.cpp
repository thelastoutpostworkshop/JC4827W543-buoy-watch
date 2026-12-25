#include "Feed.h"
#include <Arduino.h>
#include <WiFi.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <esp_heap_caps.h>
#include <new>

namespace {
constexpr char stationsUrl[] = "https://www.ndbc.noaa.gov/activestations.xml";
constexpr char reportsUrl[] = "https://www.ndbc.noaa.gov/data/latest_obs/latest_obs.txt";
constexpr int maxFile = 512 * 1024;
constexpr uint32_t pollEvery = 300000, retryAfter = 60000;
QueueHandle_t updates;
Feed feed{};
buoy::Catalog *catalog;
buoy::History *history;
char *buffer;

// Read the complete response before touching the current station list or history.
// ESP-IDF decodes chunked transfers and checks the server against its CA bundle.
bool download(const char *url) {
  esp_http_client_config_t cfg{};
  cfg.url = url;
  cfg.crt_bundle_attach = esp_crt_bundle_attach;
  cfg.timeout_ms = 12000;
  cfg.buffer_size = 4096;
  cfg.user_agent = "BuoyWatch/0.1 (ESP32)";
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
  Serial.printf("[NOAA] %s HTTP %d, %d bytes, %s\n", url, status, n,
                success ? "complete" : (err == ESP_OK ? "incomplete" : esp_err_to_name(err)));
  return success;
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
  history->summarize(time(nullptr), feed.data);
  xQueueOverwrite(updates, &feed);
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
  Serial.printf("[NOAA] %d reports, %d buoys, %d wave readings\n",
                rows, feed.data.reporting, feed.data.waveCount);
  return true;
}

void runFeed(void *) {
  uint32_t lastPoll = 0, interval = 0, lastSummary = 0;
  bool connected = false;
  for (;;) {
    bool online = WiFi.status() == WL_CONNECTED;
    if (online && !connected) {
      configTime(0, 0, "pool.ntp.org", "time.cloudflare.com", "time.google.com");
      Serial.println("[WiFi] connected, synchronizing UTC");
      publish("Synchronizing UTC");
      interval = 0;
    }
    connected = online;
    if (online && time(nullptr) > 1704067200 && millis() - lastPoll >= interval) {
      interval = refresh() ? pollEvery : retryAfter;
      lastPoll = millis();
    }
    // Expire old observations even when downloads or Wi-Fi fail.
    if (millis() - lastSummary >= 30000) {
      lastSummary = millis();
      publish(feed.status, feed.fault);
    }
    delay(500);
  }
}
} // namespace

bool startFeed() {
  updates = xQueueCreate(1, sizeof(Feed));
  history = static_cast<buoy::History *>(ps_malloc(sizeof(buoy::History)));
  buffer = static_cast<char *>(ps_malloc(maxFile + 1));
  if (!updates || !history || !buffer) return false;
  new (history) buoy::History();
  publish("Waiting for Wi-Fi");
  return xTaskCreatePinnedToCore(runFeed, "NOAA", 12288, nullptr, 1, nullptr, 0) == pdPASS;
}

bool readFeed(Feed &out) {
  return updates && xQueueReceive(updates, &out, 0) == pdTRUE;
}

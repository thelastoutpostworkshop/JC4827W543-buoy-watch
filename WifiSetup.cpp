#include "WifiSetup.h"

#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WebServer.h>
#include <atomic>
#include <esp_random.h>
#include <esp_wifi.h>

#if __has_include("arduino_secrets.h")
#include "arduino_secrets.h"
#endif

namespace net {
namespace {
struct Credentials {
  char ssid[33];
  char password[65];
};

constexpr uint32_t setupDuration = 10 * 60 * 1000;
constexpr uint32_t connectTimeout = 25000;
constexpr uint32_t retryInterval = 60000;
char apName[20];
char apPass[9];
bool portal = false;
bool configured = false;
bool ramStorage = false;
uint32_t lastAttempt = 0;
std::atomic<bool> stopRequested{false};
std::atomic<bool> finished{false};
std::atomic<const char*> hint{"Offline"};

// Keep credentials supplied by a previous sketch intact. Trial connections
// only update the RAM copy. BuoyWatch stores one blob after successful DHCP.
wifi_config_t previousStation{};

// Serial capture can reset this board. Keep the same eight digits while
// provisioning is unfinished, then retire them when the portal closes.
void prepareSetupPassword() {
  Preferences saved;
  const bool available = saved.begin("buoywatch", false);
  uint32_t pin = available && saved.isKey("setup-pin") ? saved.getUInt("setup-pin") : 0;
  if (pin < 10000000U || pin > 99999999U) {
    pin = 10000000U + esp_random() % 90000000U;
    if (!available || saved.putUInt("setup-pin", pin) != sizeof(pin))
      Serial.println("[WiFi] Setup code valid only until restart");
  }
  snprintf(apPass, sizeof(apPass), "%08lu", (unsigned long)pin);
}

void retireSetupPassword() {
  Preferences saved;
  if (saved.begin("buoywatch", false) && saved.isKey("setup-pin"))
    saved.remove("setup-pin");
}

bool store(const Credentials& network) {
  Preferences saved;
  if (!saved.begin("buoywatch", false)) return false;
  return saved.putBytes("network", &network, sizeof(network)) == sizeof(network);
}

bool connectKnown() {
  Credentials network{};
  Preferences saved;
  if (saved.begin("buoywatch", true) &&
      saved.getBytesLength("network") == sizeof(network) &&
      saved.getBytes("network", &network, sizeof(network)) == sizeof(network) &&
      network.ssid[0] && !network.ssid[32] && !network.password[64]) {
    WiFi.begin(network.ssid, network.password);
    return true;
  }
#if defined(WIFI_SSID) && defined(WIFI_PASSWORD)
  if (strlen(WIFI_SSID) > 0) {
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    return true;
  }
#endif
  if (!previousStation.sta.ssid[0]) return false;
  if (esp_wifi_set_config(WIFI_IF_STA, &previousStation) != ESP_OK) return false;
  WiFi.begin();
  return true;
}

// The HTTP parser and connection attempts run off the drawing thread.
bool serve() {
  WebServer http(IPAddress(192, 168, 4, 1), 80);
  Credentials pending{};
  bool testing = false;
  bool accepted = false;
  uint32_t started = millis();
  uint32_t attempt = 0;
  char token[17];
  snprintf(token, sizeof(token), "%08lx%08lx", (unsigned long)esp_random(),
           (unsigned long)esp_random());

  http.on("/", HTTP_GET, [&] {
    if (http.hostHeader() != "192.168.4.1" && http.hostHeader() != "192.168.4.1:80") {
      http.send(400, "text/plain", "Open http://192.168.4.1/");
      return;
    }
    http.sendHeader("Cache-Control", "no-store");
    http.sendHeader("X-Frame-Options", "DENY");
    String form = R"PAGE(<!doctype html><meta charset=utf-8>
<meta name=viewport content="width=device-width,initial-scale=1">
<title>BuoyWatch Wi-Fi</title>
<style>body{max-width:28rem;margin:3rem auto;padding:0 1rem;background:#092038;color:#edf8ff;font:17px/1.5 system-ui}
h1{color:#85edff}input:not([type=checkbox]),button{box-sizing:border-box;display:block;width:100%;padding:.7rem;margin:.4rem 0 1rem;border:none;border-radius:6px;font:inherit}
#password{margin-bottom:0}.reveal{display:flex;gap:.55rem;align-items:center;min-height:48px;cursor:pointer}
.reveal input{width:20px;height:20px;accent-color:#85edff;margin:0}
button{background:#85edff;font-weight:bold;color:#092038}</style>
<h1>BuoyWatch</h1><p>Connect your display to a 2.4 GHz Wi-Fi network.</p>
<form method=post action="/join" autocomplete=off>
<label>Network name<input name=s required autocapitalize=none spellcheck=false maxlength=32></label>
<label>Password<input id=password type=password name=p maxlength=64 autocomplete=new-password autocapitalize=none spellcheck=false autocorrect=off></label>
<label class=reveal><input id=show type=checkbox aria-controls=password autocomplete=off>Show password</label>
<script>
const passField=document.getElementById('password'),show=document.getElementById('show');
function conceal(){show.checked=false;passField.type='password'}
show.addEventListener('change',()=>{passField.type=show.checked?'text':'password'});
passField.form.addEventListener('submit',conceal);
window.addEventListener('pagehide',conceal);
window.addEventListener('pageshow',conceal);
</script>
<input type=hidden name=t value=")PAGE";
    form += token;
    form += R"PAGE("><button>Connect</button></form>)PAGE";
    http.send(200, "text/html", form);
  });
  http.on("/join", HTTP_POST, [&] {
    if (http.arg("t") != token || !http.hasArg("p")) {
      http.send(403, "text/plain", "Reopen the setup page.");
      return;
    }
    if (testing) {
      http.send(409, "text/plain", "Already trying a network. Check the display.");
      return;
    }
    const String ssid = http.arg("s");
    const String pass = http.arg("p");
    if (!ssid.length() || ssid.length() > 32 || pass.length() > 64 ||
        strlen(ssid.c_str()) != ssid.length() || strlen(pass.c_str()) != pass.length() ||
        (pass.length() && pass.length() < 8)) {
      http.send(400, "text/plain", "Check the network name and password, then go back.");
      return;
    }
    pending = {};
    ssid.toCharArray(pending.ssid, sizeof(pending.ssid));
    pass.toCharArray(pending.password, sizeof(pending.password));
    http.send(200, "text/html", "<meta name=viewport content='width=device-width,initial-scale=1'>"
              "<p>Check the display. On success, the setup network will close.</p>"
              "<a href='/'>Try again</a>");
    hint = "Connecting...";
    testing = true;
    attempt = millis();
    WiFi.begin(pending.ssid, pending.password);
  });
  http.begin();
  hint = "Ready for setup";
  while (!stopRequested && millis() - started < setupDuration) {
    http.handleClient();
    if (stopRequested) break;
    if (testing && WiFi.status() == WL_CONNECTED && WiFi.SSID() == pending.ssid) {
      if (store(pending)) {
        accepted = true;
        hint = "Connected";
        break;
      }
      hint = "Could not save Wi-Fi";
      WiFi.disconnectAsync();
      testing = false;
    } else if (testing && millis() - attempt >= connectTimeout) {
      WiFi.disconnectAsync();
      hint = "Check name or password";
      testing = false;
    }
    delay(10);
  }
  http.stop();
  return accepted;
}

void runPortal(void*) {
  WiFi.disconnect(false, false, 1000);
  const bool accepted = !stopRequested && WiFi.softAP(apName, apPass, 1, 0, 1) &&
                        !stopRequested && serve();
  if (!accepted) WiFi.disconnect(false, false, 1000);
  WiFi.mode(WIFI_STA);
  retireSetupPassword();
  configured = accepted || connectKnown();
  finished = true;
  vTaskDelete(nullptr);
}
}  // namespace

void begin() {
  // Read the SDK's saved station before switching trial connections to RAM.
  WiFi.persistent(true);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(false);
  esp_wifi_get_config(WIFI_IF_STA, &previousStation);
  ramStorage = esp_wifi_set_storage(WIFI_STORAGE_RAM) == ESP_OK;
  WiFi.persistent(false);  // Also use RAM if the driver gets reinitialized.
  snprintf(apName, sizeof(apName), "BuoyWatch-%04X", (unsigned)(ESP.getEfuseMac() & 0xffff));
  if (!ramStorage) {
    Serial.println("[wifi] Cannot protect saved credentials. Setup disabled.");
    if (previousStation.sta.ssid[0]) {
      WiFi.begin();
      configured = true;
    }
    return;
  }
  configured = connectKnown();
  lastAttempt = millis();
  if (!configured) requestSetup();
}

void requestSetup() {
  // The previous worker may still be restoring the saved station.
  if (!ramStorage || portal) return;
  prepareSetupPassword();
  stopRequested = false;
  finished = false;
  hint = "Starting setup...";
  portal = xTaskCreate(runPortal, "wifi-setup", 8192, nullptr, 1, nullptr) == pdPASS;
}

void cancelSetup() {
  if (portal) stopRequested=true;
}

void tick() {
  if (portal) {
    if (!finished) return;
    portal = false;
    lastAttempt = millis();
  }
  if (configured && WiFi.status() != WL_CONNECTED && millis() - lastAttempt >= retryInterval) {
    lastAttempt = millis();
    WiFi.reconnect();
  }
}

// Dismiss the screen on the tap, independently of HTTP and radio shutdown.
bool inSetup() { return portal && !stopRequested; }
const char* setupName() { return apName; }
const char* setupPassword() { return apPass; }
const char* setupHint() {
  if (portal) return stopRequested ? "Reconnecting" : hint.load();
  if (WiFi.status() == WL_CONNECTED) return "Connected";
  return configured && millis() - lastAttempt < connectTimeout ? "Connecting..." : "Offline";
}
}

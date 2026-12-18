#include "wifi_functions.h"

#include "secrets.h"

#include <Arduino.h>
#include <WiFi.h>
#include <time.h>

namespace {

uint32_t lastReconnectAt = 0;
bool previouslyConnected = false;
constexpr uint32_t kWifiReconnectIntervalMs = 5000;

}  // namespace

void beginWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  configTzTime("WITA-8", "pool.ntp.org", "time.google.com");
  WiFi.begin(AppSecrets::kWifiSsid, AppSecrets::kWifiPassword);
  lastReconnectAt = millis();
  Serial.println("[WiFi] Memulai koneksi.");
}

void maintainWiFi() {
  const bool connected = WiFi.status() == WL_CONNECTED;
  if (connected && !previouslyConnected) {
    Serial.print("[WiFi] Terhubung. IP: ");
    Serial.println(WiFi.localIP());
  } else if (!connected && previouslyConnected) {
    Serial.println("[WiFi] Koneksi terputus.");
  }
  previouslyConnected = connected;

  const uint32_t now = millis();
  if (!connected && now - lastReconnectAt >= kWifiReconnectIntervalMs) {
    Serial.println("[WiFi] Mencoba menghubungkan kembali.");
    WiFi.reconnect();
    lastReconnectAt = now;
  }
}

bool isWiFiConnected() {
  return WiFi.status() == WL_CONNECTED;
}

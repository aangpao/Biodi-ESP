#ifndef SECRETS_EXAMPLE_H
#define SECRETS_EXAMPLE_H

#include <stdint.h>

namespace AppSecrets {

constexpr char kWifiSsid[] = "YOUR_WIFI_SSID";
constexpr char kWifiPassword[] = "YOUR_WIFI_PASSWORD";
constexpr char kMqttServer[] = "mqtt.flespi.io";
constexpr uint16_t kMqttPort = 1883;
constexpr char kMqttToken[] = "FlespiToken YOUR_FLESPI_TOKEN";
constexpr char kDeviceIdent[] = "YOUR_DEVICE_IDENT";

}  // namespace AppSecrets

#endif

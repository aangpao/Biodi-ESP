#ifndef MQTT_FUNCTIONS_H
#define MQTT_FUNCTIONS_H

#include "telemetry_queue.h"

void beginMqtt();
void maintainMqtt();
void publishQueuedTelemetry();

#endif

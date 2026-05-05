#ifndef MQTT_PUB_H
#define MQTT_PUB_H

#include "esp_err.h"
#include "stdbool.h"

// ─── MQTT Broker Config ───────────────────────────────────────────────────────
#define MQTT_BROKER_URL   "mqtt://35.200.152.30:1883"
#define MQTT_TOPIC        "tetra/charging_station/10000/vehicle_status/yang"
#define MQTT_QOS          1        // 0 = at most once | 1 = at least once | 2 = exactly once
#define MQTT_RETAIN       0        // 1 = broker retains last message

// ─── Payload ──────────────────────────────────────────────────────────────────
#define MQTT_PAYLOAD      "{\"person\": {\"name\": \"Vishal\", \"company\": \"Tetra\", \"location\": \"Bangalore\"}}"

// ─── Function Declarations ────────────────────────────────────────────────────
void  mqtt_app_start(void);
void  mqtt_publish(const char *topic, const char *payload);
bool  mqtt_is_connected(void);

#endif // MQTT_PUB_H
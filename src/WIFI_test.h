#ifndef WIFI_STA_H
#define WIFI_STA_H

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

// ─── WiFi Credentials ────────────────────────────────────────────────────────
#define WIFI_SSID        "AirFiber-tbegur"
#define WIFI_PASSWORD    "9014396321"   
#define WIFI_MAX_RETRIES  5

// ─── Event Group Bits ─────────────────────────────────────────────────────────
#define WIFI_CONNECTED_BIT  BIT0
#define WIFI_FAIL_BIT       BIT1

// ─── Exported Handle ──────────────────────────────────────────────────────────
extern EventGroupHandle_t wifi_event_group;

// ─── Function Declarations ────────────────────────────────────────────────────
void wifi_init_sta(void);
int  wifi_get_rssi(void);
bool wifi_is_connected(void);

#endif // WIFI_STA_H
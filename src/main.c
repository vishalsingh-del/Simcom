#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "esp_log.h"

#include "WIFI_test.h"
#include "mqtt_pub.h"
#include "uart_handler.h"

static const char *TAG = "Main";

void app_main(void)
{
    // ── 1. Initialize NVS ─────────────────────────────────────────────────────
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // ── 2. Initialize UART ────────────────────────────────────────────────────
    uart_handler_init();

    // ── 3. Connect to WiFi ────────────────────────────────────────────────────
    wifi_init_sta();

    // ── 4. Start MQTT ─────────────────────────────────────────────────────────
    if (wifi_is_connected()) {
        ESP_LOGI(TAG, "WiFi ready — starting MQTT...");
        mqtt_app_start();
    } else {
        ESP_LOGE(TAG, "WiFi failed — skipping MQTT.");
    }

    // ── 5. Main Loop — Publish UART data when available ───────────────────────
    char payload[UART_BUF_SIZE];

    while (1) {
        if (uart_has_new_data()) {

            uart_get_data(payload, sizeof(payload));
            ESP_LOGI(TAG, "New UART data ready: %s", payload);

            if (mqtt_is_connected()) {
                mqtt_publish(MQTT_TOPIC, payload);
            } else {
                ESP_LOGW(TAG, "MQTT not connected — data dropped: %s", payload);
            }

            uart_clear_data();  // Clear after publishing
        }

        vTaskDelay(pdMS_TO_TICKS(100));  // Poll every 100ms
    }
}
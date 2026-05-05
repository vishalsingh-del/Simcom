#include "mqtt_pub.h"

#include <string.h>
#include "esp_log.h"
#include "mqtt_client.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

static const char *TAG = "MQTT";

static esp_mqtt_client_handle_t mqtt_client = NULL;
static bool mqtt_connected = false;

// ─── Helper: Is Connected ─────────────────────────────────────────────────────
bool mqtt_is_connected(void)
{
    return mqtt_connected;
}

// ─── Publish Function ─────────────────────────────────────────────────────────
void mqtt_publish(const char *topic, const char *payload)
{
    if (!mqtt_connected) {
        ESP_LOGW(TAG, "Cannot publish — MQTT not connected.");
        return;
    }

    int msg_id = esp_mqtt_client_publish(mqtt_client, topic, payload, 0, MQTT_QOS, MQTT_RETAIN);

    if (msg_id >= 0) {
        ESP_LOGI(TAG, " Published successfully!");
        ESP_LOGI(TAG, "   Topic   : %s", topic);
        ESP_LOGI(TAG, "   Payload : %s", payload);
        ESP_LOGI(TAG, "   Msg ID  : %d", msg_id);
    } else {
        ESP_LOGE(TAG, " Publish failed on topic: %s", topic);
    }
}

// ─── Event Handler ───────────────────────────────────────────────────────────
static void mqtt_event_handler(void *handler_args, esp_event_base_t base,
                                int32_t event_id, void *event_data)
{
    esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t) event_data;

    switch ((esp_mqtt_event_id_t) event_id) {

        case MQTT_EVENT_CONNECTED:
            ESP_LOGI(TAG, "MQTT Connected to broker: %s", MQTT_BROKER_URL);
            mqtt_connected = true;

            // ── Publish immediately after connecting ──────────────────────────
            mqtt_publish(MQTT_TOPIC, MQTT_PAYLOAD);
            break;

        case MQTT_EVENT_DISCONNECTED:
            ESP_LOGW(TAG, "  MQTT Disconnected. Will auto-reconnect...");
            mqtt_connected = false;
            break;

        case MQTT_EVENT_PUBLISHED:
            ESP_LOGI(TAG, " Broker acknowledged Msg ID: %d", event->msg_id);
            break;

        case MQTT_EVENT_ERROR:
            ESP_LOGE(TAG, " MQTT Error occurred.");
            if (event->error_handle->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT) {
                ESP_LOGE(TAG, "   TCP Error : 0x%x", event->error_handle->esp_tls_last_esp_err);
                ESP_LOGE(TAG, "   TLS Error : 0x%x", event->error_handle->esp_tls_stack_err);
                ESP_LOGE(TAG, "   Socket Err: %d",   event->error_handle->esp_transport_sock_errno);
            }
            break;

        default:
            ESP_LOGD(TAG, "Unhandled MQTT event: %ld", event_id);
            break;
    }
}

// ─── MQTT Init ────────────────────────────────────────────────────────────────
void mqtt_app_start(void)
{
    esp_mqtt_client_config_t mqtt_cfg = {
        .broker = {
            .address = {
                .uri = MQTT_BROKER_URL,
            },
        },
    };

    mqtt_client = esp_mqtt_client_init(&mqtt_cfg);

    if (mqtt_client == NULL) {
        ESP_LOGE(TAG, "Failed to initialize MQTT client.");
        return;
    }

    ESP_ERROR_CHECK(esp_mqtt_client_register_event(mqtt_client,
                                                    ESP_EVENT_ANY_ID,
                                                    mqtt_event_handler,
                                                    NULL));

    ESP_ERROR_CHECK(esp_mqtt_client_start(mqtt_client));
    ESP_LOGI(TAG, "MQTT client started. Connecting to %s ...", MQTT_BROKER_URL);
}
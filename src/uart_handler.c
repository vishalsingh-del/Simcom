#include "uart_handler.h"

#include <string.h>
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "uart_handler.h"

static const char *TAG = "UART";

// ─── Internal State ───────────────────────────────────────────────────────────
static char     uart_rx_buf[UART_BUF_SIZE];
static bool     new_data_available = false;

// ─── UART Receive Task ────────────────────────────────────────────────────────
static void uart_rx_task(void *arg)
{
    uint8_t *temp_buf = (uint8_t *) malloc(UART_BUF_SIZE);
    if (temp_buf == NULL) {
        ESP_LOGE(TAG, "Failed to allocate UART buffer.");
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(TAG, "UART RX Task started. Waiting for data on UART%d ...", UART_PORT_NUM);

    while (1) {
        // Read bytes — blocks until data arrives or timeout
        int len = uart_read_bytes(UART_PORT_NUM,
                                  temp_buf,
                                  UART_BUF_SIZE - 1,
                                  pdMS_TO_TICKS(100));  // 100ms timeout

        if (len > 0) {
            temp_buf[len] = '\0';   // Null-terminate

            // Strip trailing newline/carriage return if present
            for (int i = len - 1; i >= 0; i--) {
                if (temp_buf[i] == '\n' || temp_buf[i] == '\r') {
                    temp_buf[i] = '\0';
                } else {
                    break;
                }
            }

            // Store into shared buffer
            strncpy(uart_rx_buf, (char *) temp_buf, UART_BUF_SIZE - 1);
            uart_rx_buf[UART_BUF_SIZE - 1] = '\0';
            new_data_available = true;

            ESP_LOGI(TAG, "Received (%d bytes): %s", len, uart_rx_buf);
        }
    }

    free(temp_buf);
    vTaskDelete(NULL);
}

// ─── UART Init ────────────────────────────────────────────────────────────────
void uart_handler_init(void)
{
    uart_config_t uart_config = {
        .baud_rate  = UART_BAUD_RATE,
        .data_bits  = UART_DATA_8_BITS,
        .parity     = UART_PARITY_DISABLE,
        .stop_bits  = UART_STOP_BITS_1,
        .flow_ctrl  = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    // Install driver
    ESP_ERROR_CHECK(uart_driver_install(UART_PORT_NUM,
                                         UART_BUF_SIZE * 2,  // RX ring buffer
                                         0,                  // TX ring buffer (0 = no TX buffer)
                                         0,                  // Event queue size
                                         NULL,               // Event queue handle
                                         0));

    ESP_ERROR_CHECK(uart_param_config(UART_PORT_NUM, &uart_config));

    ESP_ERROR_CHECK(uart_set_pin(UART_PORT_NUM,
                                  UART_TX_PIN,
                                  UART_RX_PIN,
                                  UART_PIN_NO_CHANGE,    // RTS
                                  UART_PIN_NO_CHANGE));  // CTS

    ESP_LOGI(TAG, "UART%d initialized — TX: GPIO%d | RX: GPIO%d | Baud: %d",
             UART_PORT_NUM, UART_TX_PIN, UART_RX_PIN, UART_BAUD_RATE);

    // Start background RX task
    xTaskCreate(uart_rx_task, "uart_rx_task",
                UART_TASK_STACK, NULL,
                UART_TASK_PRIORITY, NULL);
}

// ─── Public API ───────────────────────────────────────────────────────────────
bool uart_has_new_data(void)
{
    return new_data_available;
}

void uart_get_data(char *out_buf, size_t buf_len)
{
    strncpy(out_buf, uart_rx_buf, buf_len - 1);
    out_buf[buf_len - 1] = '\0';
}

void uart_clear_data(void)
{
    new_data_available = false;
    memset(uart_rx_buf, 0, sizeof(uart_rx_buf));
}
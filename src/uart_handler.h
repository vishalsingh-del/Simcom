#ifndef UART_HANDLER_H
#define UART_HANDLER_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

// ─── UART Config ──────────────────────────────────────────────────────────────
#define UART_PORT_NUM       UART_NUM_1
#define UART_BAUD_RATE      115200
#define UART_TX_PIN         17          // Change to your wired TX GPIO
#define UART_RX_PIN         18          // Change to your wired RX GPIO
#define UART_BUF_SIZE       1250
#define UART_TASK_STACK     4096
#define UART_TASK_PRIORITY  5

// ─── Function Declarations ────────────────────────────────────────────────────
void    uart_handler_init(void);
bool    uart_has_new_data(void);
void    uart_get_data(char *out_buf, size_t buf_len);
void    uart_clear_data(void);

#endif // UART_HANDLER_H

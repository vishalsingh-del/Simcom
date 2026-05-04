#ifndef APP_UART_H
#define APP_UART_H

#include "simcom_os.h"

#define UART_RX_MAX_SIZE  1024   // large enough for full JSON

typedef struct
{
    int   length;
    int   port;
    char  data[UART_RX_MAX_SIZE];
} UartRxMsg_t;

extern sMsgQRef g_uart_to_mqtt_q;
extern UartRxMsg_t g_uart_msg;


void Uart2Vishal_StartTask(void);

#endif

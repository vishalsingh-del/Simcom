#include <string.h>

#include "simcom_os.h"
#include "simcom_uart.h"
#include "App_UART.h"

#define LOG_ERROR(...) sAPI_UartPrintf(__VA_ARGS__)
#define LOG_INFO(...)  sAPI_UartPrintf(__VA_ARGS__)

#define UART_PORT           SC_UART
#define TX_TASK_STACK_SIZE  (1024u * 4u)
#define TX_TASK_PRIORITY    20
#define SLEEP_5_SEC         1000u

static SCuartConfiguration uart_cfg =
{
    SC_UART_BAUD_115200,
    SC_UART_WORD_LEN_8,
    SC_UART_ONE_STOP_BIT,
    SC_UART_NO_PARITY_BITS
};

static sTaskRef uart2_tx_task_ref = NULL;

int uart_init(void)
{
    if (sAPI_UartControl(UART_PORT, (SC_Uart_Control)SC_UART_OPEN) == SC_UART_RETURN_CODE_ERROR)
    {
        sAPI_UartPrintf("config_UART1 failed\r\n");
        return -1;
    }

    if (sAPI_UartSetConfig(UART_PORT, &uart_cfg) == SC_UART_RETURN_CODE_ERROR)
    {
        sAPI_UartPrintf("config_UART1 failed\r\n");
        return -1;
    }

    sAPI_UartPrintf("config_UART1 success\r\n");
    return 0;
}

static void uart2_vishal_task(void *arg)
{
    // UINT8 tx_data =1123; // 
    char *TXdata = "Hello from UART2 Vishal Task!\r\n";

    (void)arg;

    if (uart_init() != 0)
    {
        LOG_ERROR("uart2_vishal_task: UART init failed\r\n");
        return;
    }

    LOG_INFO("uart2_vishal_task: starting periodic TX on UART\r\n");

    while (1)
    {
        INT32 written = sAPI_UartWrite(UART_PORT, (UINT8 *)TXdata, strlen(TXdata));
        sAPI_UartPrintf("Return value: %d\r\n", written);

        if (written <0)
        {
            LOG_ERROR("uart2_vishal_task: sAPI_UartWrite failed (ret=%d)\r\n", written);
            sAPI_UartPrintf("Transmit failed\r\n");
        }
        else
        {
            LOG_INFO("uart2_vishal_task: sent 1 byte on UART\r\n");
            sAPI_UartPrintf("Transmit success\r\n");
        }

        sAPI_TaskSleep(SLEEP_5_SEC);
    }
}

void Uart2Vishal_StartTask(void)
{
    sAPI_TaskCreate(&uart2_tx_task_ref,
                    NULL,
                    TX_TASK_STACK_SIZE,
                    TX_TASK_PRIORITY,
                    "uart2_vishal_tx",
                    uart2_vishal_task,
                    NULL);
}

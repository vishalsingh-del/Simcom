#include <string.h>
#include "simcom_os.h"
#include "simcom_uart.h"
#include "App_UART.h"

#define UART_PORT           SC_UART
#define TX_TASK_STACK_SIZE  (1024u * 4u)
#define TX_TASK_PRIORITY    20

// sMsgQRef g_uart_to_mqtt_q = NULL;
sMsgQRef g_uart_to_mqtt_q = {0};  

static sTaskRef uart_task_ref = NULL;

/* ── Global buffer — MQTT task reads this after receiving signal ─────────── */
UartRxMsg_t g_uart_msg;   // lives in BSS, no runtime allocation
// sMutexRef g_uart_msg_mutex = NULL;  // mutex for protecting the global buffer

static SCuartConfiguration uart_cfg =
{
    SC_UART_BAUD_115200,
    SC_UART_WORD_LEN_8,
    SC_UART_ONE_STOP_BIT,
    SC_UART_NO_PARITY_BITS  
};

/* ── Accumulation buffer — static, persists across callback calls ─────────── */
static char  s_accum_buf[UART_RX_MAX_SIZE];
static int   s_accum_len = 0;

static int uart_init(void)
{
    if (sAPI_UartControl(UART_PORT, (SC_Uart_Control)SC_UART_OPEN)
        == SC_UART_RETURN_CODE_ERROR) return -1;

    if (sAPI_UartSetConfig(UART_PORT, &uart_cfg)
        == SC_UART_RETURN_CODE_ERROR) return -1;

    sAPI_UartPrintf("[UART] Init success\r\n");
    return 0;
}

/* ── Callback: accumulate chunks, send signal when full JSON received ─────── */
void MyUartCallback(SC_Uart_Port_Number UART_PORT, int event, void *param)
{
    static char  chunkBuf[1024];
    int   bytesRead = 0;

    /* Read one chunk */
    bytesRead = sAPI_UartRead(UART_PORT, (UINT8 *)chunkBuf, sizeof(chunkBuf) - 1);
    sAPI_UartPrintf("[UART] Callback: event=%d bytesRead=%d\r\n", event, bytesRead);
    if (bytesRead <= 0) return;

    chunkBuf[bytesRead] = '\0';

    /* Guard against overflow */
    if (s_accum_len + bytesRead >= UART_RX_MAX_SIZE)
    {
        sAPI_UartPrintf("[UART] Buffer overflow, resetting\r\n");
        s_accum_len = 0;
        memset(s_accum_buf, 0, sizeof(s_accum_buf));
    }

    /* Append chunk to accumulation buffer */
    memcpy(s_accum_buf + s_accum_len, chunkBuf, bytesRead);
    s_accum_len += bytesRead;
    s_accum_buf[s_accum_len] = '\0';

    sAPI_UartPrintf("[UART] Chunk +%d bytes | total=%d\r\n", bytesRead, s_accum_len);

    /* ── Check if we have a complete JSON object ─────────────────────────────
     * Count '{' and '}' — when they match, message is complete             */
    int open = 0, close = 0;
    for (int i = 0; i < s_accum_len; i++)
    {
        if (s_accum_buf[i] == '{') open++;
        if (s_accum_buf[i] == '}') close++;
    }

    if (open > 0 && open == close)
    {   
        //  sAPI_MutexLock(g_uart_msg, SC_SUSPEND);  // lock global buffer while we write into it
        /* ── Write into global buffer ────────────────────────────────────── */
        memset(&g_uart_msg, 0, sizeof(g_uart_msg));
        g_uart_msg.length = s_accum_len;
        g_uart_msg.port   = UART_PORT;
        memcpy(g_uart_msg.data, s_accum_buf, s_accum_len);
        g_uart_msg.data[s_accum_len] = '\0';
       
        // sAPI_MutexUnLock(g_uart_msg);  // unlock global buffer so MQTT task can read it

        sAPI_UartPrintf("[UART] Complete JSON (%s bytes), signalling MQTT\r\n",
                        g_uart_msg.data);

        /* ── Send a tiny "data ready" signal — NOT the big struct ────────── */
        SIM_MSG_T sig;
        memset(&sig, 0, sizeof(sig));
        sig.msg_id = 1;   /* 1 = data ready */

        if (sAPI_MsgQSendEx(g_uart_to_mqtt_q,
                            sizeof(SIM_MSG_T),      
                            (UINT8 *)&sig,
                            SC_NO_SUSPEND) != SC_SUCCESS)
        {
            sAPI_UartPrintf("[UART] Queue full, signal dropped\r\n");
        }

        /* Reset accumulator for next message */
        s_accum_len = 0;
        memset(s_accum_buf, 0, sizeof(s_accum_buf));
    }
    else
    {
        sAPI_UartPrintf("[UART] Waiting for more chunks (open=%d close=%d)\r\n",
                        open, close);
    }
}

/* ── UART task ───────────────────────────────────────────────────────────── */
static void uart_task(void *arg)
{
    (void)arg;

    /* Queue holds SIM_MSG_T (tiny signal), not the big UartRxMsg_t */
    if (sAPI_MsgQCreate(&g_uart_to_mqtt_q,
                        "UartToMqttQ",
                        sizeof(SIM_MSG_T),  
                        5,
                        SC_FIFO) != SC_SUCCESS)
    {
        sAPI_UartPrintf("[UART] Queue create failed!\r\n");
        return;
    }

    if (uart_init() != 0) return;

    if (sAPI_UartRegisterCallbackEX(UART_PORT, MyUartCallback, NULL)
        != SC_UART_RETURN_CODE_OK)
    {
        sAPI_UartPrintf("[UART] Callback register failed\r\n");
        return;
    }

    sAPI_UartPrintf("[UART] Ready, accumulating...\r\n");

    while (1)
    {
        sAPI_TaskSleep(200);
    }
}

void Uart2Vishal_StartTask(void)
{
    sAPI_TaskCreate(&uart_task_ref,
                    NULL,
                    TX_TASK_STACK_SIZE,
                    TX_TASK_PRIORITY,
                    "uart_task",
                    uart_task,
                    NULL);
}

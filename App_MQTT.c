/**
 ******************************************************************************
 * @file    MQTTpost.c
 * @brief   Publishes a hard-coded GunData structure to an MQTT broker every
 *          5 seconds using the SIMCom OpenSDK MQTT client API.
 *
 *  Broker  : tcp://35.200.152.30:1883  (plain TCP, no TLS)
 *  Topic   : tetra/charging_station/14/vehicle_status/yang
 *  Interval: 5 seconds
 ******************************************************************************
 */

/* ── Includes ────────────────────────────────────────────────────────────── */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "simcom_os.h"
#include "simcom_common.h"
#include "simcom_debug.h"
#include "simcom_mqtts_client.h"
#include "simcom_network.h"

/* ── Broker / Topic configuration ───────────────────────────────────────── */
#define MQTT_BROKER_HOST    "35.200.152.30"
#define MQTT_BROKER_PORT    1883
#define MQTT_TOPIC          "tetra/charging_station/14/vehicle_status/yang"
#define MQTT_CLIENT_ID      "simcom_gun_client_01"
#define MQTT_KEEPALIVE      60          /* seconds                          */
#define MQTT_CLEAN_SESSION  1
#define MQTT_QOS            1
#define MQTT_RETAIN         0
#define MQTT_PUBLISH_INTERVAL_MS  (5 * 200)   /* 5 s  (1 tick = ~5 ms)    */
#define MQTT_CLIENT_INDEX   0           /* SDK client slot index            */

/* ── GunData structure ───────────────────────────────────────────────────── */
/**
 * @brief  Represents a single gun / connector status at a charging station.
 */
typedef struct
{
    uint8_t  gun_id;            /* Gun / connector number (1-based)         */
    uint8_t  gun_status;        /* 0=Available, 1=Preparing, 2=Charging,
                                   3=SuspendedEV, 4=Finishing, 5=Faulted   */
    float    voltage_V;         /* Measured output voltage  (V)             */
    float    current_A;         /* Measured output current  (A)             */
    float    power_kW;          /* Instantaneous power      (kW)            */
    float    energy_kWh;        /* Energy delivered in this session (kWh)   */
    uint8_t  soc_percent;       /* Vehicle State-of-Charge  (%)            */
    uint16_t session_time_s;    /* Elapsed session time     (seconds)       */
    uint8_t  connector_type;    /* 0=CCS2, 1=CHAdeMO, 2=AC-Type2           */
    char     vehicle_id[32];    /* Vehicle / RFID identifier                */
} GunData_t;

/* ── Hard-coded sample payload ───────────────────────────────────────────── */
static const GunData_t g_gunData =
{
    .gun_id          = 1,
    .gun_status      = 2,                   /* Charging                     */
    .voltage_V       = 400.5f,
    .current_A       = 32.0f,
    .power_kW        = 12.8f,
    .energy_kWh      = 7.34f,
    .soc_percent     = 65,
    .session_time_s  = 1800,                /* 30 minutes                   */
    .connector_type  = 0,                   /* CCS2                         */
    .vehicle_id      = "VH-TN38-2024-001",
};

/* ── Message queue for incoming MQTT messages ────────────────────────────── */
static sMsgQRef g_mqtt_recv_msgq;

/* ── Lost-connection callback ────────────────────────────────────────────── */

/**
 * @brief  Called by the MQTT stack when the broker connection is lost.
 *         Per SDK guidance (demo_mqtt.c), do NOT reconnect directly here;
 *         send a message-queue event to another task instead.
 * @param  index  Client slot index.
 * @param  cause  Disconnect cause code.
 */
/* FIX 4: Register a lost-connection callback as shown in demo_mqtt.c.
          Without this the SDK may not clean up internal state correctly
          when the TCP link drops, causing subsequent reconnects to fail. */
static void MQTTpost_LostConnCb(int index, int cause)
{
    sAPI_Debug("[MQTTpost] Connection lost (index=%d cause=%d)", index, cause);
    /* TODO: send a reconnect request to MQTTpost_Task via a message queue
             instead of reconnecting directly from this callback.           */
}

/* ── Internal helpers ────────────────────────────────────────────────────── */

/**
 * @brief  Serialise GunData_t into a compact JSON string.
 * @param  data    Pointer to GunData_t.
 * @param  buf     Output buffer.
 * @param  buf_sz  Size of output buffer.
 * @return Length of the JSON string written (excluding null-terminator).
 */
static int GunData_toJSON(const GunData_t *data, char *buf, int buf_sz)
{
    static const char *gun_status_str[] =
        { "Available", "Preparing", "Charging",
          "SuspendedEV", "Finishing", "Faulted" };

    static const char *connector_str[] =
        { "CCS2", "CHAdeMO", "AC-Type2" };

    uint8_t  st  = (data->gun_status  < 6) ? data->gun_status  : 5;
    uint8_t  ct  = (data->connector_type < 3) ? data->connector_type : 0;

    return snprintf(buf, buf_sz,
        "{"
            "\"gun_id\":%u,"
            "\"gun_status\":\"%s\","
            "\"voltage_V\":%.2f,"
            "\"current_A\":%.2f,"
            "\"power_kW\":%.3f,"
            "\"energy_kWh\":%.3f,"
            "\"soc_percent\":%u,"
            "\"session_time_s\":%u,"
            "\"connector_type\":\"%s\","
            "\"vehicle_id\":\"%s\""
        "}",
        data->gun_id,
        gun_status_str[st],
        data->voltage_V,
        data->current_A,
        data->power_kW,
        data->energy_kWh,
        data->soc_percent,
        data->session_time_s,
        connector_str[ct],
        data->vehicle_id
    );
}

/**
 * @brief  Wait until the module has a packet-data network registration.
 */
static void MQTTpost_waitForNetwork(void)
{
    int      pGreg    = 0;
    unsigned int ret  = 0;

    sAPI_Debug("[MQTTpost] Waiting for network registration...");
    while (1)
    {
        ret = sAPI_NetworkGetCgreg(&pGreg);

        /* FIX 3: Accept both home (1) and roaming (5) registration,
                  matching the check used in demo_mqtt.c.
                  The original code only checked pGreg == 1, so the task
                  would hang forever on a roaming SIM.                      */
        if (pGreg == 1 || pGreg == 5)
        {
            sAPI_Debug("[MQTTpost] Network registered (cgreg=%d ret=%u)", pGreg, ret);
            break;
        }
        sAPI_Debug("[MQTTpost] Network NOT ready (cgreg=%d ret=%u), retry in 5s", pGreg, ret);
        sAPI_TaskSleep(5 * 200);
    }
}

/**
 * @brief  Initialise the MQTT stack and connect to the broker.
 * @return TRUE on success, FALSE on failure.
 */
static BOOL MQTTpost_connect(void)
{
    SCmqttReturnCode ret;
    char host[64];

    /* 1. Start MQTT subsystem */
    ret = sAPI_MqttStart(-1);
    if (ret != SC_MQTT_RESULT_SUCCESS)
    {
        sAPI_Debug("[MQTTpost] sAPI_MqttStart failed (%d)", ret);
        return FALSE;
    }
    sAPI_Debug("[MQTTpost] MQTT stack started");

    /* 2. Acquire a client slot
     *
     * FIX 1: Corrected sAPI_MqttAccq() call to match the actual SDK
     *        signature used in demo_mqtt.c:
     *
     *   sAPI_MqttAccq(taskRef, taskAttr, index, clientId, ssl_enable, msgq)
     *
     *  - Added the leading (taskRef=0, taskAttr=NULL) pair that was missing.
     *  - The 5th argument is ssl_enable, NOT clean_session.
     *    Plain TCP requires ssl_enable = 0; passing MQTT_CLEAN_SESSION (1)
     *    here was incorrectly enabling SSL and causing the connect to fail.
     */
    ret = sAPI_MqttAccq(0,                    /* taskRef  (unused, pass 0)  */
                        NULL,                 /* taskAttr (unused, pass NULL)*/
                        MQTT_CLIENT_INDEX,    /* client slot index           */
                        MQTT_CLIENT_ID,       /* client ID string            */
                        0,                    /* ssl_enable: 0 = plain TCP   */
                        g_mqtt_recv_msgq);    /* inbound message queue       */
    if (ret != SC_MQTT_RESULT_SUCCESS)
    {
        sAPI_Debug("[MQTTpost] sAPI_MqttAccq failed (%d)", ret);
        return FALSE;
    }
    sAPI_Debug("[MQTTpost] MQTT client slot acquired (index=%d)", MQTT_CLIENT_INDEX);

    /* 3. Register lost-connection callback BEFORE connecting (FIX 4) */
    sAPI_MqttConnLostCb(MQTTpost_LostConnCb);

    /* 4. Connect — plain TCP, no TLS, no username/password
     *
     * FIX 2: Corrected sAPI_MqttConnect() call to match the actual SDK
     *        signature used in demo_mqtt.c:
     *
     *   sAPI_MqttConnect(taskRef, taskAttr, index, host,
     *                    aliveTime, cleanSession, username, password)
     *
     *  The original call was missing the leading (taskRef, taskAttr) pair,
     *  so every argument after NULL was shifted by one position, causing
     *  the host string to be interpreted as aliveTime (and so on), which
     *  made the connection always fail.
     */
    snprintf(host, sizeof(host) - 1, "tcp://%s:%d", MQTT_BROKER_HOST, MQTT_BROKER_PORT);
    ret = sAPI_MqttConnect(0,                   /* taskRef  (unused, pass 0)  */
                           NULL,                /* taskAttr (unused, pass NULL)*/
                           MQTT_CLIENT_INDEX,   /* client slot index           */
                           host,                /* broker URI                  */
                           MQTT_KEEPALIVE,      /* keep-alive interval (s)     */
                           MQTT_CLEAN_SESSION,  /* clean session flag          */
                           NULL,                /* username — not required     */
                           NULL);               /* password — not required     */
    if (ret != SC_MQTT_RESULT_SUCCESS)
    {
        sAPI_Debug("[MQTTpost] sAPI_MqttConnect failed (%d) host=%s", ret, host);
        sAPI_MqttRel(MQTT_CLIENT_INDEX);
        return FALSE;
    }
    sAPI_Debug("[MQTTpost] Connected to %s", host);
    return TRUE;
}

/* ── Public task entry ───────────────────────────────────────────────────── */

/**
 * @brief  MQTT publish task — connects to the broker, then publishes
 *         GunData as JSON every 5 seconds indefinitely.
 *
 *  Create this task from sc_application.c via:
 *      MQTTpost_StartTask();
 */
void MQTTpost_Task(void *arg)
{
    char            payload[512];
    int             payload_len;
    SCmqttReturnCode ret;

    (void)arg;

    /* Wait for a live data connection */
    MQTTpost_waitForNetwork();

    /* Connect (retry until successful) */
    while (!MQTTpost_connect())
    {
        sAPI_Debug("[MQTTpost] Connect failed, retrying in 10s...");
        sAPI_TaskSleep(10 * 200);
    }

    sAPI_Debug("[MQTTpost] Starting publish loop (topic: %s)", MQTT_TOPIC);

    while (1)
    {
        /* Build JSON payload from the hard-coded GunData */
        payload_len = GunData_toJSON(&g_gunData, payload, sizeof(payload));
        if (payload_len <= 0)
        {
            sAPI_Debug("[MQTTpost] JSON serialisation error");
            sAPI_TaskSleep(MQTT_PUBLISH_INTERVAL_MS);
            continue;
        }

        sAPI_Debug("[MQTTpost] Publishing (%d bytes): %s", payload_len, payload);

        /* Set topic */
        ret = sAPI_MqttTopic(MQTT_CLIENT_INDEX, MQTT_TOPIC, strlen(MQTT_TOPIC));
        if (ret != SC_MQTT_RESULT_SUCCESS)
        {
            sAPI_Debug("[MQTTpost] sAPI_MqttTopic failed (%d)", ret);
            sAPI_TaskSleep(MQTT_PUBLISH_INTERVAL_MS);
            continue;
        }

        /* Set payload */
        ret = sAPI_MqttPayload(MQTT_CLIENT_INDEX, payload, payload_len);
        if (ret != SC_MQTT_RESULT_SUCCESS)
        {
            sAPI_Debug("[MQTTpost] sAPI_MqttPayload failed (%d)", ret);
            sAPI_TaskSleep(MQTT_PUBLISH_INTERVAL_MS);
            continue;
        }

        /* Publish */
        ret = sAPI_MqttPub(MQTT_CLIENT_INDEX, MQTT_QOS, 60, MQTT_RETAIN, 0);
        if (ret == SC_MQTT_RESULT_SUCCESS)
        {
            sAPI_Debug("[MQTTpost] Publish SUCCESS");
        }
        else
        {
            sAPI_Debug("[MQTTpost] Publish FAILED (ret=%d), will retry next cycle", ret);
        }

        /* Wait 5 seconds before next publish */
        sAPI_TaskSleep(MQTT_PUBLISH_INTERVAL_MS);
    }
}

/* ── Task creation helper ────────────────────────────────────────────────── */

/**
 * @brief  Creates the message queue and spawns the MQTTpost_Task.
 *         Call once from sc_application.c / userSpace_Main().
 */
void MQTTpost_StartTask(void)
{
    sTaskRef task_ref = NULL;

    /* Message queue for inbound MQTT data (required by sAPI_MqttAccq) */
    if (SC_SUCCESS != sAPI_MsgQCreate(&g_mqtt_recv_msgq,
                                      "mqtt_gun_recv_q",
                                      sizeof(SIM_MSG_T),
                                      4,
                                      SC_FIFO))
    {
        sAPI_Debug("[MQTTpost] Failed to create receive message queue");
        return;
    }

    if (SC_SUCCESS != sAPI_TaskCreate(&task_ref,
                                      NULL,
                                      SC_DEFAULT_THREAD_STACKSIZE * 2,
                                      SC_DEFAULT_TASK_PRIORITY,
                                      (char *)"mqtt_gun_pub",
                                      MQTTpost_Task,
                                      NULL))
    {
        sAPI_Debug("[MQTTpost] Failed to create MQTTpost_Task");
        return;
    }

    sAPI_Debug("[MQTTpost] MQTTpost_Task created successfully");
}
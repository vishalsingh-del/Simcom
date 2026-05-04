#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "simcom_os.h"
#include "simcom_common.h"
#include "simcom_mqtts_client.h"
#include "simcom_network.h"
#include "simcom_uart.h"

/* ── Broker / Topic configuration ───────────────────────────────────────── */
#define MQTT_BROKER_HOST          "35.200.152.30"
#define MQTT_BROKER_PORT          1883
#define MQTT_TOPIC                "tetra/charging_station/14/vehicle_status/yang"
#define MQTT_CLIENT_ID            "simcom_gun_client_01"
#define MQTT_KEEPALIVE            60          /* seconds                    */
#define MQTT_CLEAN_SESSION        1
#define MQTT_PUBLISH_INTERVAL_MS  (5 * 200)  /* 5 s  (1 tick = ~5 ms)      */
#define MQTT_CLIENT_INDEX         0           /* SDK client slot index       */
#define MQTT_PDP_INDEX            -1          /* PDP context / profile index */
#define MQTT_CONNACK_TIMEOUT      (10 * 200) /* 10 s in ticks               */
#define MQTT_PUBACK_TIMEOUT       (5  * 200) /*  5 s in ticks               */
#define MQTT_RECV_QUEUE_DEPTH     8           /* increased from 4            */


static sMsgQRef g_mqtt_recv_msgq = NULL;


void MQTT_init(void){
if(sAPI_MqttStart(MQTT_PDP_INDEX)!= SC_MQTT_RESULT_SUCCESS)
{
    sAPI_UartPrintf("MQTT start failed");
}
else
{
    sAPI_UartPrintf("MQTT started successfully\n"); 
}
   // Step 2: Acquire client
   if(sAPI_MqttAccq( SC_MQTT_OP_SET, NULL, 0, "MQTT_CLIENT_ID", 0, g_mqtt_recv_msgq) != SC_MQTT_RESULT_SUCCESS)
   {
       sAPI_UartPrintf("Failed to acquire MQTT client\n");
   }
   else
   {
       sAPI_UartPrintf("MQTT client acquired successfully\n");
   }  
    SCmqttResultType ret = sAPI_MqttConnect(SC_MQTT_OP_SET,
                           NULL,            
                           MQTT_CLIENT_INDEX,
                           "tcp://35.200.152.30:1883",
                           MQTT_KEEPALIVE,
                           MQTT_CLEAN_SESSION,
                           NULL,            /* username – not required      */
                           NULL);           /* password – not required      */

}
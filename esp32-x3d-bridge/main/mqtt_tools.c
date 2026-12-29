#include <stdint.h>

#include "esp_log.h"
#include "esp_mac.h"
#include "mqtt.h"

#include "mqtt_tools.h"

static const char TAG[] = "MQTO";

const char *mqtt_status[] = {
        "off",
        "start",
        "idle",
        "pairing",
        "reading",
        "writing",
};

// Prefix used for mqtt topics
char *mqtt_topic_prefix;
int mqtt_topic_prefix_len;

// status topic
char *mqtt_topic_status;

static mqtt_status_t status = MQTT_STATUS_OFF;

void mqtt_tools_init(void)
{
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);

    mqtt_topic_prefix_len = asprintf(&mqtt_topic_prefix, "device/x3d/%02x%02x%02x", mac[3], mac[4], mac[5]);
    asprintf(&mqtt_topic_status, "%s/status", mqtt_topic_prefix);
}

void mqtt_tools_set_status(mqtt_status_t new_status)
{
    status = new_status;
    ESP_LOGI(TAG, "Status: %s", mqtt_status[status]);
    mqtt_publish(mqtt_topic_status, mqtt_status[status], strlen(mqtt_status[status]), 0, 1);
}

bool mqtt_tools_is_idle(void)
{
    return status == MQTT_STATUS_IDLE;
}

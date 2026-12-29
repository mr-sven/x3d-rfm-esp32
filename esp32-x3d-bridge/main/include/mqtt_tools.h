#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef enum
{
    MQTT_STATUS_OFF,
    MQTT_STATUS_START,
    MQTT_STATUS_IDLE,
    MQTT_STATUS_PAIRING,
    MQTT_STATUS_READING,
    MQTT_STATUS_WRITING,
} mqtt_status_t;

extern const char *mqtt_status[];

// Prefix used for mqtt topics
extern char *mqtt_topic_prefix;
extern int mqtt_topic_prefix_len;

// status topic
extern char *mqtt_topic_status;

void mqtt_tools_init(void);
void mqtt_tools_set_status(mqtt_status_t new_status);
bool mqtt_tools_is_idle(void);

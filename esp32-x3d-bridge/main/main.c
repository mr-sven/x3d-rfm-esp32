/**
 * @file main.c
 * @author Sven Fabricius (sven.fabricius@livediesel.de)
 * @brief Direct IDF Implementation of X3D ESP32 Gateway
 * @version 0.1
 * @date 2023-11-15
 *
 * @copyright Copyright (c) 2023
 *
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_system.h"
#include "esp_log.h"
#include "nvs_flash.h"

#include "config.h"
#include "wifi.h"
#include "rfm.h"
#include "x3d_handler.h"
#include "mqtt.h"
#include "mqtt_tools.h"

static const char TAG[] = "MAIN";

uint8_t x3d_rx_buffer[64];
uint8_t x3d_tx_buffer[64];
TickType_t x3d_last_rx_ts;

TaskHandle_t processing_task_handle = NULL;

/**
 * @brief Wrapper for xTaskCreate to check if a processing task is already executed
 *
 * @param pxTaskCode
 * @param pcName
 * @param usStackDepth
 * @param pvParameters
 */
void execute_task(TaskFunction_t pxTaskCode, const char *const pcName, const configSTACK_DEPTH_TYPE usStackDepth, void *const pvParameters)
{
    if (processing_task_handle != NULL)
    {
        ESP_LOGE(TAG, "X3D message processing in progress");
        return;
    }
    ESP_LOGI(TAG, "Start: %s", pcName);
    xTaskCreate(pxTaskCode, pcName, usStackDepth, pvParameters, 10, &processing_task_handle);
}

/**
 * @brief Task end funktion.
 * Set status to idle, optional frees arg pointer and deletes task.
 *
 * @param arg optional pointer to data to free
 */
static void __attribute__((noreturn)) end_task(void *arg)
{
    if (arg != NULL)
    {
        free(arg);
    }
    processing_task_handle = NULL;
    vTaskDelete(NULL);
    while (1)
        ; // should not be reached
}

/**
 * @brief Task end funktion.
 * Set status to idle, optional frees arg pointer and deletes task.
 *
 * @param arg optional pointer to data to free
 */
static void __attribute__((noreturn)) next_task(TaskFunction_t pxTaskCode, const char *const pcName, const configSTACK_DEPTH_TYPE usStackDepth, void *const pvParameters, void *arg)
{
    if (arg != NULL)
    {
        free(arg);
    }
    processing_task_handle = NULL;
    execute_task(pxTaskCode, pcName, usStackDepth, pvParameters);
    vTaskDelete(NULL);
    while (1)
        ; // should not be reached
}

void x3d_processor(uint8_t *buffer)
{
    // store last rx time to check if air is free.
    x3d_last_rx_ts = xTaskGetTickCount();

    // ESP_LOG_BUFFER_HEX_LEVEL(TAG, buffer, buffer[0], ESP_LOG_INFO);

    memcpy(x3d_rx_buffer, buffer, buffer[0]);
    if (processing_task_handle != NULL)
    {
        xTaskNotifyGive(processing_task_handle);
    }
}

void handle_rm_net_cmd(uint8_t network, char *topic, char *data)
{
    char *token;
    token = strtok_r(topic, "/", &topic);
    if (strcmp("cmd", token) == 0)
    {
        ESP_LOGI(TAG, "x3d_rm network cmd: %d %s", network, data);
    }
}

void handle_rm_cmd(char *topic, char *data)
{
    char *token;
    token = strtok_r(topic, "/", &topic);
    if (strcmp("cmd", token) == 0)
    {
        ESP_LOGI(TAG, "x3d_rm command: %s", data);
    }
    else if (strncmp("net-", token, 4) == 0)
    {
        // move after net;
        token += 4;

        // parse network number
        uint8_t network = strtoul(token, &token, 10);
        if (x3d_handler_rm_net_valid(network))
        {
            handle_rm_net_cmd(network, topic, data);
        }
    }
}

void handle_root_cmd(char *data)
{
    ESP_LOGI(TAG, "root command: %s", data);
}

void mqtt_data(char *topic, char *data)
{
    // match device
    if (strncmp(topic, mqtt_topic_prefix, mqtt_topic_prefix_len) != 0)
    {
        return;
    }

    // move pointer to remove prefix
    topic += mqtt_topic_prefix_len;
    if (*topic == '/')
    {
        topic++;
    }
    ESP_LOGI(TAG, "subtopic: %s", topic);

    char *token;
    token = strtok_r(topic, "/", &topic);
    if (strcmp("cmd", token) == 0)
    {
        handle_root_cmd(data);
    }
    else if (strcmp("rm", token) == 0)
    {
        handle_rm_cmd(topic, data);
    }
}

void mqtt_connected(void)
{
    mqtt_tools_set_status(MQTT_STATUS_START);

    char *topic;
    asprintf(&topic, "%s/cmd", mqtt_topic_prefix);
    mqtt_subscribe(topic, 0);
    free(topic);

    asprintf(&topic, "%s/+/cmd", mqtt_topic_prefix);
    mqtt_subscribe(topic, 0);
    free(topic);

    asprintf(&topic, "%s/+/+/cmd", mqtt_topic_prefix);
    mqtt_subscribe(topic, 0);
    free(topic);

    asprintf(&topic, "%s/+/+/+/cmd", mqtt_topic_prefix);
    mqtt_subscribe(topic, 0);
    free(topic);

    mqtt_tools_set_status(MQTT_STATUS_IDLE);
}

void app_main(void)
{
    // Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // start WIFI
    ESP_ERROR_CHECK(wifi_init_sta());

    mqtt_tools_init();

    ESP_ERROR_CHECK(rfm_init());

    ESP_ERROR_CHECK(config_init());
    ESP_ERROR_CHECK(config_load());

    for (int i = 0; i < x3d_rm_net_count; i++)
    {
        ESP_LOGI(TAG, "X3D RM Net %02x mask: %04x", i + 0x84, x3d_rm_net_list[i].device_mask);
        for (int d = 0; d < 16; d++)
        {
            if (x3d_rm_net_list[i].profile_list[d] >= 0)
            {
                ESP_LOGI(TAG, "device %d profile: %s", d, x3d_profile_list[x3d_rm_net_list[i].profile_list[d]]);
            }
        }
    }

    mqtt_app_start(mqtt_topic_status, mqtt_status[MQTT_STATUS_OFF], strlen(mqtt_status[MQTT_STATUS_OFF]), 0, 1);

    vTaskDelay(pdMS_TO_TICKS(5000));
    // execute_task(device_pairing_task, "device_pairing_task", 2048, NULL);
    //  execute_task(device_data_task, "device_data_task", 2048, NULL);
    //
}

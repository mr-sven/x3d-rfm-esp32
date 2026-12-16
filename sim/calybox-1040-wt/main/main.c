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
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_system.h"
#include "esp_log.h"

#include "rfm.h"
#include "x3d.h"
#include "x3d_bytes.h"
#include "x3d_pped.h"

#define MODE_NONE 0
#define MODE_PAIR 1

static const char TAG[] = "MAIN";

x3d_context_t x3d_ctx = {
        .device_id = 0xe44dce,
        .magic_id  = 1,
        .msg_no    = 1,
};

uint8_t x3d_buffer[64];
uint8_t x3d_tx_buffer[64];
TickType_t x3d_last_rx_ts;

uint16_t global_mode = 0x0739;
uint16_t zone1_mode  = 0x22f6;
uint16_t zone2_mode  = 0x22f6;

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

    memcpy(x3d_buffer, buffer, buffer[0]);
    if (processing_task_handle != NULL)
    {
        xTaskNotifyGive(processing_task_handle);
    }
}

void x3d_transmit(void)
{
    // TODO: check x3d_last_rx_ts for free air
    TickType_t last_send_time = xTaskGetTickCount();
    do
    {
        ESP_LOG_BUFFER_HEX_LEVEL(TAG, x3d_tx_buffer, x3d_tx_buffer[0], ESP_LOG_INFO);
        vTaskDelayUntil(&last_send_time, pdMS_TO_TICKS(X3D_MSG_DELAY_MS));
        rfm_transfer(x3d_tx_buffer, x3d_tx_buffer[0]);
    } while (x3d_proto_dec_retry(x3d_tx_buffer) > 0);
    rfm_receive();
}

static bool request_16(x3d_pped_register_t *reg_data)
{
    if (reg_data->reg_payload_length != 0)
    {
        return false;
    }
    uint8_t data[]               = {0x30, 0x30, 0x00, 0x3f, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00};
    reg_data->reg_payload_length = sizeof(data);
    memcpy(reg_data->reg_payload, data, reg_data->reg_payload_length);
    return true;
}

static bool request_17(x3d_pped_register_t *reg_data)
{
    if (reg_data->reg_payload_length != 2)
    {
        return false;
    }
    uint16_t sub_reg;
    x3d_read_le_u16(&sub_reg, reg_data->reg_payload, 0);
    if (sub_reg != 0xffff)
    {
        return false;
    }
    uint8_t data[]               = {0x03, 0x00, 0x01, 0xe5, 0x01, 0x05};
    reg_data->reg_payload_length = sizeof(data);
    memcpy(reg_data->reg_payload, data, reg_data->reg_payload_length);
    return true;
}

static bool request_meter(x3d_pped_register_t *reg_data)
{
    if (reg_data->reg_payload_length != 3)
    {
        return false;
    }
    x3d_pped_reg_ext_t *req = (x3d_pped_reg_ext_t *)&reg_data->reg_payload;
    if (req->offset != 0)
    {
        return false;
    }
    x3d_pped_meter_t meter = {
            .month   = 11,
            .weekday = 6,
            .day     = 22,
            .year    = 26,
            .value   = 27765763,
            .unk0    = 0xffffffff,
            .unk1    = 0xffff,
            .unk2    = 0xff,
    };
    reg_data->reg_payload_length = sizeof(x3d_pped_meter_t) + 3;
    memcpy(&reg_data->reg_payload[3], &meter, sizeof(x3d_pped_meter_t));
    return true;
}

static bool request_zone_mode(x3d_pped_register_t *reg_data)
{
    if (reg_data->reg_payload_length != 2)
    {
        return false;
    }
    uint16_t sub_reg;
    x3d_read_le_u16(&sub_reg, reg_data->reg_payload, 0);
    if (sub_reg == 1)
    {
        int off                      = x3d_write_le_u16(zone1_mode, reg_data->reg_payload, 2);
        reg_data->reg_payload_length = off;
    }
    else if (sub_reg == 2)
    {
        int off                      = x3d_write_le_u16(0x27ff, reg_data->reg_payload, 2);
        off                          = x3d_write_le_u16(zone2_mode, reg_data->reg_payload, off);
        reg_data->reg_payload_length = off;
    }
    else
    {
        return false;
    }
    return true;
}

static bool request_zone_temp(x3d_pped_register_t *reg_data)
{
    if (reg_data->reg_payload_length != 2)
    {
        return false;
    }
    uint16_t sub_reg;
    x3d_read_le_u16(&sub_reg, reg_data->reg_payload, 0);
    if (sub_reg == 1)
    {
        int off                      = x3d_write_le_u16(2076, reg_data->reg_payload, 2);
        reg_data->reg_payload_length = off;
    }
    else if (sub_reg == 2)
    {
        int off                      = x3d_write_le_u16(0x8000, reg_data->reg_payload, 2);
        off                          = x3d_write_le_u16(2076, reg_data->reg_payload, off);
        reg_data->reg_payload_length = off;
    }
    else
    {
        return false;
    }
    return true;
}

static bool request_consumption_total(x3d_pped_register_t *reg_data)
{
    if (reg_data->reg_payload_length != 3)
    {
        return false;
    }
    x3d_pped_reg_ext_t *req = (x3d_pped_reg_ext_t *)&reg_data->reg_payload;

    x3d_pped_consumption_total_t total = {
            .month   = 11,
            .weekday = 6,
            .day     = 22,
            .year    = 26,
    };

    if (req->unk == 15 && req->offset == 0 && req->type == 4) // month upper 9-12
    {
        req->unk                     = 1;
        total.values[0]              = 0xffffffff; // 9
        total.values[1]              = 339381;     // 10
        total.values[2]              = 209161;     // 11
        total.values[3]              = 0xffffffff; // 12
        total.values[4]              = 0xffffffff;
        total.values[5]              = 0xffffffff;
        total.values[6]              = 0xffffffff;
        total.values[7]              = 0xffffffff;
        reg_data->reg_payload_length = sizeof(x3d_pped_consumption_total_t) + 3;
        memcpy(&reg_data->reg_payload[3], &total, sizeof(x3d_pped_consumption_total_t));
        return true;
    }
    else if (req->unk == 0 && req->offset == 0 && req->type == 4) // month lower 1-8
    {
        total.values[0]              = 0xffffffff; // 1
        total.values[1]              = 0xffffffff; // 2
        total.values[2]              = 0xffffffff; // 3
        total.values[3]              = 0xffffffff; // 4
        total.values[4]              = 0xffffffff; // 5
        total.values[5]              = 0xffffffff; // 6
        total.values[6]              = 0xffffffff; // 7
        total.values[7]              = 0xffffffff; // 8
        reg_data->reg_payload_length = sizeof(x3d_pped_consumption_total_t) + 3;
        memcpy(&reg_data->reg_payload[3], &total, sizeof(x3d_pped_consumption_total_t));
        return true;
    }
    else if (req->unk == 15 && req->offset == 0 && req->type == 5) // year -2 -1 0
    {
        req->unk                     = 3;
        req->end                     = true;
        total.values[0]              = 0xffffffff;
        total.values[1]              = 263708;
        total.values[2]              = 531159;
        total.values[3]              = 0xffffffff;
        total.values[4]              = 0xffffffff;
        total.values[5]              = 0xffffffff;
        total.values[6]              = 0xffffffff;
        total.values[7]              = 0xffffffff;
        reg_data->reg_payload_length = sizeof(x3d_pped_consumption_total_t) + 3;
        memcpy(&reg_data->reg_payload[3], &total, sizeof(x3d_pped_consumption_total_t));
        return true;
    }

    return false;
}

static bool request_consumption_detail(x3d_pped_register_t *reg_data)
{
    if (reg_data->reg_payload_length != 3)
    {
        return false;
    }
    x3d_pped_reg_ext_t *req = (x3d_pped_reg_ext_t *)&reg_data->reg_payload;

    x3d_pped_consumption_detail_t detail = {
            .month   = 11,
            .weekday = 6,
            .day     = 22,
            .year    = 26,
    };

    switch (req->type)
    {
    case 4: // month detail
        switch (req->offset)
        {
        case 0:
            detail.heating   = 85402;
            detail.cooling   = 0xffffffff;
            detail.hot_water = 40580;
            detail.outlets   = 49730;
            detail.other     = 33449;
            break;
        case 1:
            detail.heating   = 105197;
            detail.cooling   = 0xffffffff;
            detail.hot_water = 59374;
            detail.outlets   = 89417;
            detail.other     = 85393;
            req->end         = true;
            break;
        default:
            detail.heating   = 0;
            detail.cooling   = 0xffffffff;
            detail.hot_water = 0;
            detail.outlets   = 0;
            detail.other     = 0;
            req->end         = true;
            break;
        }
        break;
    case 5: // year detail
        switch (req->offset)
        {
        case 0:
            detail.heating   = 198669;
            detail.cooling   = 0xffffffff;
            detail.hot_water = 104360;
            detail.outlets   = 142100;
            detail.other     = 120590;
            break;
        case 1:
            detail.heating   = 94801;
            detail.cooling   = 0xffffffff;
            detail.hot_water = 34957;
            detail.outlets   = 50395;
            detail.other     = 83555;
            req->end         = true;
            break;
        default:
            detail.heating   = 0;
            detail.cooling   = 0xffffffff;
            detail.hot_water = 0;
            detail.outlets   = 0;
            detail.other     = 0;
            req->end         = true;
            break;
        }
        break;
    }
    reg_data->reg_payload_length = sizeof(x3d_pped_consumption_detail_t) + 3;
    memcpy(&reg_data->reg_payload[3], &detail, sizeof(x3d_pped_consumption_detail_t));
    return true;
}

static bool request_set_zone_mode(x3d_pped_register_t *reg_data)
{
    if (reg_data->reg_payload_length < 4 || !reg_data->is_write)
    {
        return false;
    }
    uint16_t sub_reg;
    uint16_t new_mode;
    x3d_read_le_u16(&sub_reg, reg_data->reg_payload, 0);
    if (sub_reg == 1)
    {
        x3d_read_le_u16(&new_mode, reg_data->reg_payload, 2);
        zone1_mode                   = (zone1_mode & 0xff00) | (new_mode & 0x00ff);
        int off                      = x3d_write_le_u16(zone1_mode, reg_data->reg_payload, 2);
        reg_data->reg_payload_length = off;
    }
    else if (sub_reg == 2)
    {
        x3d_read_le_u16(&new_mode, reg_data->reg_payload, 4);
        zone2_mode                   = (zone2_mode & 0xff00) | (new_mode & 0x00ff);
        int off                      = x3d_write_le_u16(0x27ff, reg_data->reg_payload, 2);
        off                          = x3d_write_le_u16(zone2_mode, reg_data->reg_payload, off);
        reg_data->reg_payload_length = off;
    }
    else
    {
        return false;
    }
    return true;
}

static bool request_current(x3d_pped_register_t *reg_data)
{
    if (reg_data->reg_payload_length != 3)
    {
        return false;
    }
    x3d_pped_reg_ext_t *req = (x3d_pped_reg_ext_t *)&reg_data->reg_payload;
    if (req->offset != 0)
    {
        return false;
    }
    x3d_pped_current_t current = {
            .month   = 11,
            .weekday = 6,
            .day     = 22,
            .year    = 26,
            .value1  = 400,
            .value2  = 0,
            .value3  = 4400,
            .value4  = 0,
            .value5  = 4500,
    };

    reg_data->reg_payload_length = sizeof(x3d_pped_current_t) + 3;
    memcpy(&reg_data->reg_payload[3], &current, sizeof(x3d_pped_current_t));
    return true;
}

static bool request_global_mode(x3d_pped_register_t *reg_data)
{
    if (reg_data->reg_payload_length < 2)
    {
        return false;
    }
    uint16_t sub_reg;
    x3d_read_le_u16(&sub_reg, reg_data->reg_payload, 0);

    if (reg_data->reg_payload_length == 4 && reg_data->is_write)
    {
        x3d_read_le_u16(&global_mode, reg_data->reg_payload, 2);
        return true;
    }
    if (sub_reg == 1)
    {
        int off                      = x3d_write_le_u16(global_mode, reg_data->reg_payload, 2);
        reg_data->reg_payload_length = off;
    }
    else if (sub_reg == 2)
    {
        int off                      = x3d_write_le_u16(0x073f, reg_data->reg_payload, 2);
        off                          = x3d_write_le_u16(global_mode, reg_data->reg_payload, off);
        reg_data->reg_payload_length = off;
    }
    else
    {
        return false;
    }
    return true;
}

static void device_data_task(void *arg)
{
    for (;;)
    {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        // ESP_LOG_BUFFER_HEX_LEVEL(TAG, x3d_buffer, x3d_buffer[0], ESP_LOG_INFO);
        x3d_pped_register_t reg_data;
        if (x3d_pped_parse_register_req(x3d_buffer, &x3d_ctx, &reg_data) != 0)
        {
            continue;
        }

        reg_data.retry_cnt++;
        int delay                 = reg_data.retry_cnt * X3D_MSG_DELAY_MS;
        TickType_t last_send_time = xTaskGetTickCount();

        if (reg_data.peer_device_id != 0x68d9d7)
        {
            continue;
        }

        ESP_LOGI(TAG, "Read reg: %d pl: %d", reg_data.reg, reg_data.reg_payload_length);

        bool response = false;
        switch (reg_data.reg)
        {

        case 16:
            response = request_16(&reg_data);
            break;

        case 17:
            response = request_17(&reg_data);
            break;

        case 272:
            response = request_meter(&reg_data);
            break;

        case 273:
            response = request_zone_mode(&reg_data);
            break;

        case 274:
            response = request_zone_temp(&reg_data);
            break;

        case 528:
            response = request_consumption_total(&reg_data);
            break;

        case 784:
            response = request_consumption_detail(&reg_data);
            break;

        case 785:
            response = request_set_zone_mode(&reg_data);
            break;

        case 1040:
            response = request_current(&reg_data);
            break;

        case 1041:
            response = request_global_mode(&reg_data);
            break;

        case 1553:
            if (reg_data.reg_payload_length == 2)
            {
                uint16_t sub_reg;
                x3d_read_le_u16(&sub_reg, reg_data.reg_payload, 0);
                if (sub_reg == 1)
                {
                    uint8_t data[]              = {0x01, 0x00, 0x00, 0x00};
                    reg_data.reg_payload_length = sizeof(data);
                    memcpy(reg_data.reg_payload, data, reg_data.reg_payload_length);
                    response = true;
                }
            }
            break;
        default:
            break;
        }

        if (response)
        {
            x3d_pped_register_resp(x3d_tx_buffer, &x3d_ctx, &reg_data);
            vTaskDelayUntil(&last_send_time, pdMS_TO_TICKS(delay));
            x3d_transmit();
        }
        else
        {
            if (reg_data.reg_payload_length > 0)
            {
                ESP_LOG_BUFFER_HEX_LEVEL(TAG, reg_data.reg_payload, reg_data.reg_payload_length, ESP_LOG_INFO);
            }
        }
    }
    end_task(arg);
}

static void device_pairing_task(void *arg)
{
    for (;;)
    {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        uint8_t retry_cnt;
        uint32_t peer_device_id;
        uint16_t peer_magic_id;

        if (x3d_pped_parse_pairing_req(x3d_buffer, &peer_device_id, &retry_cnt, &peer_magic_id) != 0)
        {
            continue;
        }

        retry_cnt++;
        int delay                 = retry_cnt * X3D_MSG_DELAY_MS;
        TickType_t last_send_time = xTaskGetTickCount();

        x3d_pped_pairing_resp(x3d_tx_buffer, &x3d_ctx, peer_device_id);

        vTaskDelayUntil(&last_send_time, pdMS_TO_TICKS(delay));
        x3d_transmit();

        next_task(device_data_task, "device_data_task", 2048, NULL, arg);
    }
    end_task(arg);
}

void app_main(void)
{
    ESP_ERROR_CHECK(rfm_init());
    vTaskDelay(pdMS_TO_TICKS(5000));
    execute_task(device_pairing_task, "device_pairing_task", 2048, NULL);
    // execute_task(device_data_task, "device_data_task", 2048, NULL);
}

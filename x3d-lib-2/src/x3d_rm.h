/**
 * @file x3d_rm.h
 * @author Sven Fabricius (sven.fabricius@livediesel.de)
 * @brief
 * @version 1.0
 * @date 2026-11-21
 *
 * @copyright Copyright (c) 2026
 *
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>

#include "x3d_types.h"

#define X3D_RM_IDX_PAYLOAD_TRANSFER      1
#define X3D_RM_IDX_PAYLOAD_TRANSFER_ACK  3
#define X3D_RM_IDX_PAYLOAD_TARGET        5
#define X3D_RM_IDX_PAYLOAD_ACTION        7
#define X3D_RM_IDX_PAYLOAD_PAIR_SLOT     7
#define X3D_RM_IDX_PAYLOAD_REGISTER_HIGH 8
#define X3D_RM_IDX_PAYLOAD_PAIR_SLOT_ADD 8
#define X3D_RM_IDX_PAYLOAD_REGISTER_LOW  9
#define X3D_RM_IDX_PAYLOAD_PAIR_TOKEN    9
#define X3D_RM_IDX_PAYLOAD_TARGET_ACK    10
#define X3D_RM_IDX_PAYLOAD_PAIR_STAT     11
#define X3D_RM_IDX_PAYLOAD_REGISTER_DATA 12

typedef struct
{
    uint8_t network;
    uint16_t transfer;
    uint16_t target;
} x3d_rm_target_data_t;

typedef struct
{
    uint8_t retry_cnt;
    uint8_t register_high;
    uint8_t register_low;
    uint16_t transfer_ack;
    uint16_t target_ack;
    uint16_t data[16];
} x3d_rm_register_data_t;

typedef struct
{
    uint8_t retry_cnt;
    uint16_t ack_mask;
    uint8_t target_device_no;
    uint16_t token;
} x3d_rm_pair_data_t;

/**
 * @brief Prepares X3D RM Temp request.
 *
 * @param buffer pointer to the message buffer
 * @param ctx pointer to x3d_context contain device id, msg number and magic id
 * @return zero if request prepared
 */
int x3d_rm_temp_req(uint8_t *buffer, x3d_context_t *ctx, x3d_rm_target_data_t *target, bool external, float temp);

int x3d_rm_read_reg_req(uint8_t *buffer, x3d_context_t *ctx, x3d_rm_target_data_t *target, uint8_t register_high, uint8_t register_low);

int x3d_rm_parse_read_reg_resp(uint8_t *tx_buffer, uint8_t *rx_buffer, x3d_rm_register_data_t *data);

int x3d_rm_write_reg_single_req(uint8_t *buffer, x3d_context_t *ctx, x3d_rm_target_data_t *target, uint8_t register_high, uint8_t register_low, uint16_t data);

int x3d_rm_pair_req(uint8_t *buffer, x3d_context_t *ctx, x3d_rm_target_data_t *target, x3d_rm_pair_data_t *data);

int x3d_rm_parse_pair_resp(uint8_t *tx_buffer, uint8_t *rx_buffer, x3d_rm_pair_data_t *data);

int x3d_rm_pair_ack_req(uint8_t *buffer, x3d_context_t *ctx, x3d_rm_target_data_t *target, x3d_rm_pair_data_t *data);

int x3d_rm_parse_pair_ack_resp(uint8_t *tx_buffer, uint8_t *rx_buffer, x3d_rm_pair_data_t *data);

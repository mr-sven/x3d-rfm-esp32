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

/*
 * Register map, as seen on a Tydom Home (03.27.34) with RF 4890 receivers and Tybox 5101 thermostats.
 * Values are 16 bit little endian, one data slot per paired receiver (slot = bit in the target mask).
 *
 *   15 11  read  : ambient temperature in 1/100 degC, last value sent by the thermostat (Tydom polls it every 20 min)
 *   16 01  read  : function (0x0101 seen on every receiver, thermostat reads it on wake-up)
 *   16 11  read  : low byte = setpoint * 2, high byte = status flags
 *                  (0x08 timed override active, 0x20 off; 0xf5 in the low byte while off)
 *   16 31  write : setpoint * 2 in the low byte, high byte 0x07 = permanent, 0x0f = timed override;
 *                  0x01ff (bytes ff 01) = off, 0x00ff (bytes ff 00) = on (back to the stored setpoint)
 *   16 41  read/write : 0x0001 on every receiver, written as 0x0739 by the Tybox before an off/on change
 *   16 61  read/write : remaining override time in minutes (0x003c = 60 min), counted down by the receiver
 *                  every minute; 0xffff = no end, 0x0000 = no override
 *   14 01  write : 0x0000 puts the receiver in pairing mode ("Association mode" in the Tydom app)
 *   e0 00  action 0 (reset) : removes the receiver from the sender's network (unpair)
 */

/**
 * @brief Prepares an RM temperature message (action 8, no register): sends an ambient temperature to the target receivers,
 * like a thermostat does every 5 minutes.
 *
 * @param buffer pointer to the message buffer
 * @param ctx pointer to x3d_context contain device id, msg number and magic id
 * @param target network, transfer mask (all paired slots) and target mask (slots to address, must be part of the transfer mask)
 * @param external true if the value comes from an external sensor (first byte of the extended header)
 * @param temp temperature in degC, sent in 1/100 degC
 * @return zero if request prepared, -1 if the target mask is not part of the transfer mask
 */
int x3d_rm_temp_req(uint8_t *buffer, x3d_context_t *ctx, x3d_rm_target_data_t *target, bool external, float temp);

/**
 * @brief Prepares an RM register read request (action 1). The high nibble of the action byte holds the highest target slot,
 * one empty 16 bit data slot is added per slot up to it; each receiver fills its own slot while the message travels through the mesh.
 *
 * @param buffer pointer to the message buffer
 * @param ctx pointer to x3d_context contain device id, msg number and magic id
 * @param target network, transfer mask and target mask (at least one slot, must be part of the transfer mask)
 * @param register_high register high byte (e.g. 0x16)
 * @param register_low register low byte (e.g. 0x11)
 * @return zero if request prepared, -1 if the target mask is empty or not part of the transfer mask
 */
int x3d_rm_read_reg_req(uint8_t *buffer, x3d_context_t *ctx, x3d_rm_target_data_t *target, uint8_t register_high, uint8_t register_low);

/**
 * @brief Parses a mesh copy of a read or write request and merges it into data. Call it for every received copy:
 * copies with a retry count not above data->retry_cnt are ignored, acknowledge masks and data slots are or-ed together.
 *
 * @param tx_buffer pointer to the sent request, its header must match the received message
 * @param rx_buffer pointer to the received message
 * @param data accumulated result: transfer_ack / target_ack (slots that answered), register and data per slot;
 *             set to zero before the first call
 * @return zero if the copy was merged, -1 if data is NULL, -2 if the message does not belong to the request or is older
 */
int x3d_rm_parse_read_reg_resp(uint8_t *tx_buffer, uint8_t *rx_buffer, x3d_rm_register_data_t *data);

/**
 * @brief Prepares an RM register write request with the same value for every target slot, other slots are sent as zero.
 * The receivers acknowledge it like a read (target_ack), parse the copies with x3d_rm_parse_read_reg_resp.
 * Note: a Tydom Home sends action 9 (write) for this, e.g. "04 7f00 0000 0100 09 1631 0000 1c07" for 14.0 degC on slot 0.
 *
 * @param buffer pointer to the message buffer
 * @param ctx pointer to x3d_context contain device id, msg number and magic id
 * @param target network, transfer mask and target mask (at least one slot, must be part of the transfer mask)
 * @param register_high register high byte (e.g. 0x16)
 * @param register_low register low byte (e.g. 0x31)
 * @param data 16 bit value, written little endian (e.g. 0x071c = 14.0 degC permanent)
 * @return zero if request prepared, -1 if the target mask is empty or not part of the transfer mask
 */
int x3d_rm_write_reg_single_req(uint8_t *buffer, x3d_context_t *ctx, x3d_rm_target_data_t *target, uint8_t register_high, uint8_t register_low, uint16_t data);

/**
 * @brief Prepares the first pairing message (status e0, target 0xff1f) for a receiver waiting in pairing mode
 * (button pressed 3 s, or register 14 01 written by an already paired controller).
 * The first free bit of the transfer mask becomes the new slot (data->target_device_no).
 *
 * @param buffer pointer to the message buffer
 * @param ctx pointer to x3d_context contain device id, msg number and magic id
 * @param target network and transfer mask of the slots already paired (target is not used)
 * @param data pairing state, initialised here (slot, ack mask, token 0, retry count 0)
 * @return zero if request prepared
 */
int x3d_rm_pair_req(uint8_t *buffer, x3d_context_t *ctx, x3d_rm_target_data_t *target, x3d_rm_pair_data_t *data);

/**
 * @brief Parses an answer to x3d_rm_pair_req. When the new slot has answered, its 16 bit token is stored in data->token.
 *
 * @param tx_buffer pointer to the sent pairing request
 * @param rx_buffer pointer to the received message
 * @param data pairing state from x3d_rm_pair_req
 * @return zero if the copy was handled (check data->token), -1 if data is NULL, -2 if the message does not belong to the request or is older
 */
int x3d_rm_parse_pair_resp(uint8_t *tx_buffer, uint8_t *rx_buffer, x3d_rm_pair_data_t *data);

/**
 * @brief Prepares the pairing confirmation (status e5) that sends the token back to the new receiver.
 *
 * @param buffer pointer to the message buffer
 * @param ctx pointer to x3d_context contain device id, msg number and magic id
 * @param target same network and transfer mask as for x3d_rm_pair_req
 * @param data pairing state with the token received from the receiver
 * @return zero if request prepared
 */
int x3d_rm_pair_ack_req(uint8_t *buffer, x3d_context_t *ctx, x3d_rm_target_data_t *target, x3d_rm_pair_data_t *data);

/**
 * @brief Parses an answer to x3d_rm_pair_ack_req: pairing is complete when the new slot acknowledges with the same token.
 *
 * @param tx_buffer pointer to the sent confirmation
 * @param rx_buffer pointer to the received message
 * @param data pairing state with the token
 * @return zero if the receiver confirmed the token, -1 if data is NULL, -2 if the message does not belong to the request or is older,
 *         -3 if the slot did not answer or the token differs
 */
int x3d_rm_parse_pair_ack_resp(uint8_t *tx_buffer, uint8_t *rx_buffer, x3d_rm_pair_data_t *data);

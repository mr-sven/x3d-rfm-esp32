/**
 * @file x3d_rm.c
 * @author Sven Fabricius (sven.fabricius@livediesel.de)
 * @brief
 * @version 1.0
 * @date 2026-11-21
 *
 * @copyright Copyright (c) 2026
 *
 */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#include "x3d_bytes.h"
#include "x3d_rm.h"
#include "x3d_proto.h"

#define X3D_RM_MSG_TYPE_DATA    1
#define X3D_RM_ACTION_RESET     0
#define X3D_RM_ACTION_READ      1
#define X3D_RM_ACTION_NONE      8
#define X3D_RM_ACTION_WRITE     9
#define X3D_RM_ACTION_SLOT_MASK 0xf0

static inline int get_highest_bit(uint16_t value)
{
    return sizeof(unsigned int) * 8 - __builtin_clz(value) - 1;
}

static inline int no_of_devices(uint16_t mask)
{
    return __builtin_popcount(mask);
}

static inline int get_lowest_zerobit(uint16_t value)
{
    return __builtin_ctz(~value);
}

static x3d_msg_t *rm_parse(uint8_t *tx_buffer, uint8_t *rx_buffer, uint8_t retry_cnt)
{
    if (tx_buffer == NULL || rx_buffer == NULL)
    {
        return NULL;
    }

    /*
     * It is possible to make all checks by hand:
     *  * message number
     *  * message type
     *  * message id
     *  * device id
     *  * header checksum
     * It is easier and faster to do a memcmp over the whole message header, because it will always returned 1 to 1 by the responding device.
     */
    // get length of the request message header
    uint8_t check_length = (tx_buffer[X3D_IDX_HEADER_LEN] & X3D_HEADER_LENGTH_MASK) + X3D_IDX_HEADER_LEN;

    // if header does not match, ignore
    if (memcmp(tx_buffer, rx_buffer, check_length) != 0)
    {
        return NULL;
    }

    /*
     * I don't know how the data processing is done in deltadore devices, here is how I do it.
     * Every mesh device has its own bits in bitfields and 16bit data response slots, so we can assume the following.
     * As long as the retry value is greater than the current one, we can bitwise or the whole payload except the retry value.
     * In general all mesh device update their payloads so the the highest retry value packet should contain all data.
     * But if the Mesh is cut in half, so that not all devices can communicate to all and only the station has the whole connectivity, it could
     * be possible that some data is missing, so the following process continiously updates the data.
     *
     * There may be a gap, for example in pairing process the paring pin is also a shared 16bit field, but if more than one device is in pairing,
     * then all devices return the same retry count value, so the message with the overlapping pin should be ignored.
     */

    x3d_msg_t *msg = x3d_proto_parse_verify_msg(rx_buffer);
    if (msg == NULL)
    {
        return NULL;
    }

    if (retry_cnt >= msg->payload[X3D_PAYLOAD_IDX_RETRY])
    {
        free(msg);
        return NULL;
    }

    return msg;
}

int x3d_rm_temp_req(uint8_t *buffer, x3d_context_t *ctx, x3d_rm_target_data_t *target, bool external, float temp)
{
    if ((target->transfer & target->target) != target->target)
    {
        return -1;
    }

    uint16_t temp_data   = temp * 100.0;
    uint8_t ext_header[] = {external, temp_data & 0xff, (temp_data >> 8) & 0xff};

    x3d_msg_t *msg = x3d_proto_init_message(X3D_RM_MSG_TYPE_DATA, ctx->device_id, target->network);
    x3d_proto_prepare_message_header(msg, &ctx->msg_no, X3D_HEADER_FLAG_NONE, X3D_HEADER_STATUS_0_5, 0x98, 8, ext_header, sizeof(ext_header), &ctx->magic_id);

    msg->payload_length                 = 12;
    msg->payload[X3D_PAYLOAD_IDX_RETRY] = X3D_RETRY_MASK & 1;
    x3d_write_le_u16(target->transfer, msg->payload, X3D_RM_IDX_PAYLOAD_TRANSFER);
    x3d_write_le_u16(0, msg->payload, X3D_RM_IDX_PAYLOAD_TRANSFER_ACK);
    x3d_write_le_u16(target->target, msg->payload, X3D_RM_IDX_PAYLOAD_TARGET);
    msg->payload[X3D_RM_IDX_PAYLOAD_ACTION]        = X3D_RM_ACTION_NONE;
    msg->payload[X3D_RM_IDX_PAYLOAD_REGISTER_HIGH] = 0;
    msg->payload[X3D_RM_IDX_PAYLOAD_REGISTER_LOW]  = 0;
    x3d_write_le_u16(0, msg->payload, X3D_RM_IDX_PAYLOAD_TARGET_ACK);

    x3d_proto_write_to_buffer(buffer, msg);
    free(msg);
    return 0;
}

int x3d_rm_read_reg_req(uint8_t *buffer, x3d_context_t *ctx, x3d_rm_target_data_t *target, uint8_t register_high, uint8_t register_low)
{
    if (target->target == 0 || (target->transfer & target->target) != target->target)
    {
        return -1;
    }

    int max_target_bit  = get_highest_bit(target->target);
    int data_slot_count = max_target_bit + 1;

    x3d_msg_t *msg = x3d_proto_init_message(X3D_RM_MSG_TYPE_DATA, ctx->device_id, target->network);
    x3d_proto_prepare_message_header(msg, &ctx->msg_no, X3D_HEADER_FLAG_NONE, X3D_HEADER_STATUS_0_5, 0x98, 0, NULL, 0, &ctx->magic_id);

    msg->payload_length                 = 12 + (data_slot_count * sizeof(uint16_t));
    msg->payload[X3D_PAYLOAD_IDX_RETRY] = X3D_RETRY_MASK & 2;
    x3d_write_le_u16(target->transfer, msg->payload, X3D_RM_IDX_PAYLOAD_TRANSFER);
    x3d_write_le_u16(0, msg->payload, X3D_RM_IDX_PAYLOAD_TRANSFER_ACK);
    x3d_write_le_u16(target->target, msg->payload, X3D_RM_IDX_PAYLOAD_TARGET);
    msg->payload[X3D_RM_IDX_PAYLOAD_ACTION]        = X3D_RM_ACTION_READ | ((max_target_bit << 4) & X3D_RM_ACTION_SLOT_MASK);
    msg->payload[X3D_RM_IDX_PAYLOAD_REGISTER_HIGH] = register_high;
    msg->payload[X3D_RM_IDX_PAYLOAD_REGISTER_LOW]  = register_low;
    x3d_write_le_u16(0, msg->payload, X3D_RM_IDX_PAYLOAD_TARGET_ACK);
    memset(&msg->payload[X3D_RM_IDX_PAYLOAD_REGISTER_DATA], 0, data_slot_count * sizeof(uint16_t));

    x3d_proto_write_to_buffer(buffer, msg);
    free(msg);
    return 0;
}

int x3d_rm_parse_read_reg_resp(uint8_t *tx_buffer, uint8_t *rx_buffer, x3d_rm_register_data_t *data)
{
    if (data == NULL)
    {
        return -1;
    }

    x3d_msg_t *msg = rm_parse(tx_buffer, rx_buffer, data->retry_cnt);
    if (msg == NULL)
    {
        return -2;
    }
    data->retry_cnt = msg->payload[X3D_PAYLOAD_IDX_RETRY];

    uint16_t read_u16;
    x3d_read_le_u16(&read_u16, msg->payload, X3D_RM_IDX_PAYLOAD_TRANSFER_ACK);
    data->transfer_ack |= read_u16;

    x3d_read_le_u16(&read_u16, msg->payload, X3D_RM_IDX_PAYLOAD_TARGET_ACK);
    data->target_ack |= read_u16;

    data->register_high = msg->payload[X3D_RM_IDX_PAYLOAD_REGISTER_HIGH];
    data->register_low  = msg->payload[X3D_RM_IDX_PAYLOAD_REGISTER_LOW];

    int data_slot_count = ((msg->payload[X3D_RM_IDX_PAYLOAD_ACTION] & X3D_RM_ACTION_SLOT_MASK) >> 4) + 1;
    int data_p          = X3D_RM_IDX_PAYLOAD_REGISTER_DATA;
    for (int i = 0; i < data_slot_count; i++)
    {
        data_p = x3d_read_le_u16(&read_u16, msg->payload, data_p);
        data->data[i] |= read_u16;
    }

    free(msg);
    return 0;
}

int x3d_rm_write_reg_single_req(uint8_t *buffer, x3d_context_t *ctx, x3d_rm_target_data_t *target, uint8_t register_high, uint8_t register_low, uint16_t data)
{
    if (target->target == 0 || (target->transfer & target->target) != target->target)
    {
        return -1;
    }

    int max_target_bit  = get_highest_bit(target->target);
    int data_slot_count = max_target_bit + 1;

    x3d_msg_t *msg = x3d_proto_init_message(X3D_RM_MSG_TYPE_DATA, ctx->device_id, target->network);
    x3d_proto_prepare_message_header(msg, &ctx->msg_no, X3D_HEADER_FLAG_NONE, X3D_HEADER_STATUS_0_5, 0x98, 0, NULL, 0, &ctx->magic_id);

    msg->payload_length                 = 12 + (data_slot_count * sizeof(uint16_t));
    msg->payload[X3D_PAYLOAD_IDX_RETRY] = X3D_RETRY_MASK & 2;
    x3d_write_le_u16(target->transfer, msg->payload, X3D_RM_IDX_PAYLOAD_TRANSFER);
    x3d_write_le_u16(0, msg->payload, X3D_RM_IDX_PAYLOAD_TRANSFER_ACK);
    x3d_write_le_u16(target->target, msg->payload, X3D_RM_IDX_PAYLOAD_TARGET);
    msg->payload[X3D_RM_IDX_PAYLOAD_ACTION]        = X3D_RM_ACTION_WRITE | ((max_target_bit << 4) & X3D_RM_ACTION_SLOT_MASK);
    msg->payload[X3D_RM_IDX_PAYLOAD_REGISTER_HIGH] = register_high;
    msg->payload[X3D_RM_IDX_PAYLOAD_REGISTER_LOW]  = register_low;
    int data_p                                     = x3d_write_le_u16(0, msg->payload, X3D_RM_IDX_PAYLOAD_TARGET_ACK);
    for (int i = 0; i < data_slot_count; i++)
    {
        if ((1 << i) & target->target)
        {
            data_p = x3d_write_le_u16(data, msg->payload, data_p);
        }
        else
        {
            data_p = x3d_write_le_u16(0, msg->payload, data_p);
        }
    }

    x3d_proto_write_to_buffer(buffer, msg);
    free(msg);
    return 0;
}

int x3d_rm_parse_pair_resp(uint8_t *tx_buffer, uint8_t *rx_buffer, x3d_rm_pair_data_t *data)
{
    if (data == NULL)
    {
        return -1;
    }

    x3d_msg_t *msg = rm_parse(tx_buffer, rx_buffer, data->retry_cnt);
    if (msg == NULL)
    {
        return -2;
    }

    data->retry_cnt = msg->payload[X3D_PAYLOAD_IDX_RETRY];
    uint16_t read_u16;
    x3d_read_le_u16(&read_u16, msg->payload, X3D_RM_IDX_PAYLOAD_TRANSFER_ACK);
    if ((read_u16 & data->ack_mask) == data->ack_mask)
    {
        x3d_read_le_u16(&data->token, msg->payload, X3D_RM_IDX_PAYLOAD_PAIR_TOKEN);
    }

    free(msg);
    return 0;
}

int x3d_rm_pair_req(uint8_t *buffer, x3d_context_t *ctx, x3d_rm_target_data_t *target, x3d_rm_pair_data_t *data)
{
    x3d_msg_t *msg = x3d_proto_init_message(X3D_RM_MSG_TYPE_DATA, ctx->device_id, target->network);
    x3d_proto_prepare_message_header(msg, &ctx->msg_no, X3D_HEADER_FLAG_NONE, X3D_HEADER_STATUS_0_PAIR, 0x98, 0, NULL, 0, &ctx->magic_id);

    // get first free slot
    data->target_device_no = get_lowest_zerobit(target->transfer);
    uint8_t target_slot    = data->target_device_no;

    // generate ack mask from slot number
    data->ack_mask  = 1 << target_slot;
    data->token     = 0;
    data->retry_cnt = 0;

    // add unknown high nibble flag
    if (no_of_devices(target->transfer) > 0 && target_slot & 0x01)
    {
        target_slot |= 0x10;
    }

    msg->payload_length                 = 12;
    msg->payload[X3D_PAYLOAD_IDX_RETRY] = X3D_RETRY_MASK & 4;
    x3d_write_le_u16(target->transfer, msg->payload, X3D_RM_IDX_PAYLOAD_TRANSFER);
    x3d_write_le_u16(0, msg->payload, X3D_RM_IDX_PAYLOAD_TRANSFER_ACK);
    x3d_write_le_u16(0xff1f, msg->payload, X3D_RM_IDX_PAYLOAD_TARGET);
    msg->payload[X3D_RM_IDX_PAYLOAD_PAIR_SLOT]     = target_slot;
    msg->payload[X3D_RM_IDX_PAYLOAD_PAIR_SLOT_ADD] = 0;
    x3d_write_le_u16(data->token, msg->payload, X3D_RM_IDX_PAYLOAD_PAIR_TOKEN);
    msg->payload[X3D_RM_IDX_PAYLOAD_PAIR_STAT] = 0xe0;

    x3d_proto_write_to_buffer(buffer, msg);
    free(msg);
    return 0;
}

int x3d_rm_pair_ack_req(uint8_t *buffer, x3d_context_t *ctx, x3d_rm_target_data_t *target, x3d_rm_pair_data_t *data)
{
    x3d_msg_t *msg = x3d_proto_init_message(X3D_RM_MSG_TYPE_DATA, ctx->device_id, target->network);
    x3d_proto_prepare_message_header(msg, &ctx->msg_no, X3D_HEADER_FLAG_NONE, X3D_HEADER_STATUS_0_PAIR, 0x98, 0, NULL, 0, &ctx->magic_id);

    // get first free slot
    data->target_device_no = get_lowest_zerobit(target->transfer);
    uint8_t target_slot    = data->target_device_no;

    // generate ack mask from slot number
    data->ack_mask  = 1 << target_slot;
    data->retry_cnt = 0;

    // add unknown high nibble flag
    if (no_of_devices(target->transfer) > 0 && target_slot & 0x01)
    {
        target_slot |= 0x10;
    }

    msg->payload_length                 = 12;
    msg->payload[X3D_PAYLOAD_IDX_RETRY] = X3D_RETRY_MASK & 4;
    x3d_write_le_u16(target->transfer, msg->payload, X3D_RM_IDX_PAYLOAD_TRANSFER);
    x3d_write_le_u16(0, msg->payload, X3D_RM_IDX_PAYLOAD_TRANSFER_ACK);
    x3d_write_le_u16(0xff1f, msg->payload, X3D_RM_IDX_PAYLOAD_TARGET);
    msg->payload[X3D_RM_IDX_PAYLOAD_PAIR_SLOT]     = target_slot;
    msg->payload[X3D_RM_IDX_PAYLOAD_PAIR_SLOT_ADD] = 0;
    x3d_write_le_u16(data->token, msg->payload, X3D_RM_IDX_PAYLOAD_PAIR_TOKEN);
    msg->payload[X3D_RM_IDX_PAYLOAD_PAIR_STAT] = 0xe5;

    x3d_proto_write_to_buffer(buffer, msg);
    free(msg);
    return 0;
}

int x3d_rm_parse_pair_ack_resp(uint8_t *tx_buffer, uint8_t *rx_buffer, x3d_rm_pair_data_t *data)
{
    if (data == NULL)
    {
        return -1;
    }

    x3d_msg_t *msg = rm_parse(tx_buffer, rx_buffer, data->retry_cnt);
    if (msg == NULL)
    {
        return -2;
    }

    data->retry_cnt = msg->payload[X3D_PAYLOAD_IDX_RETRY];
    uint16_t read_u16;
    x3d_read_le_u16(&read_u16, msg->payload, X3D_RM_IDX_PAYLOAD_TRANSFER_ACK);
    if ((read_u16 & data->ack_mask) == data->ack_mask)
    {
        uint16_t read_u16;
        x3d_read_le_u16(&read_u16, msg->payload, X3D_RM_IDX_PAYLOAD_PAIR_TOKEN);
        if (data->token == read_u16)
        {
            free(msg);
            return 0;
        }
    }

    free(msg);
    return -3;
}

#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "../src/x3d_rm.h"
#include "helpers.h"

void test_x3d_rm_temp_req(void)
{
    x3d_context_t ctx = {
            .device_id = 0x123456,
            .magic_id  = 65535, // test rollover
            .msg_no    = 255,   // test rollover
    };
    x3d_rm_target_data_t target = {
            .network  = 0x84,
            .transfer = 0x1234,
            .target   = 0x1010,
    };
    uint8_t buffer[64];
    x3d_rm_temp_req(buffer, &ctx, &target, true, 12.34);
    assert(ctx.msg_no == 1);
    assert(ctx.magic_id == 1);

    uint8_t test_result[] = {0x21, 0xFF, 0x01, 0x01, 0x0F, 0x56, 0x34, 0x12, 0x84, 0x05, 0x98, 0x08, 0x01, 0xD2, 0x04, 0x8C, 0xFE, 0xFB, 0xDA, 0x01, 0x34, 0x12, 0x00, 0x00, 0x10, 0x10, 0x08, 0x00, 0x00, 0x00, 0x00, 0xB6, 0xBA};
    assert(memcmp(buffer, test_result, test_result[0]) == 0);
}

void test_x3d_rm_read_reg_req(void)
{
    x3d_context_t ctx = {
            .device_id = 0x123456,
            .magic_id  = 65535, // test rollover
            .msg_no    = 255,   // test rollover
    };
    x3d_rm_target_data_t target = {
            .network  = 0x84,
            .transfer = 0x1234,
            .target   = 0x1010,
    };
    uint8_t buffer[64];
    x3d_rm_read_reg_req(buffer, &ctx, &target, 0x12, 0x34);
    assert(ctx.msg_no == 1);
    assert(ctx.magic_id == 1);

    uint8_t test_result[] = {0x38, 0xFF, 0x01, 0x01, 0x0C, 0x56, 0x34, 0x12, 0x84, 0x05, 0x98, 0x00, 0x8C, 0xFE, 0xFC, 0xB9, 0x02, 0x34, 0x12, 0x00, 0x00, 0x10, 0x10, 0xC1, 0x12, 0x34, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1D, 0xB8};
    assert(memcmp(buffer, test_result, test_result[0]) == 0);
}

void test_x3d_rm_parse_read_reg_resp(void)
{
    uint8_t tx_buffer[]         = {0x38, 0xFF, 0x01, 0x01, 0x0C, 0x56, 0x34, 0x12, 0x84, 0x05, 0x98, 0x00, 0x8C, 0xFE, 0xFC, 0xB9, 0x02, 0x34, 0x12, 0x00, 0x00, 0x10, 0x10, 0xC1, 0x12, 0x34, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1D, 0xB8};
    uint8_t rx_buffer[]         = {0x38, 0xFF, 0x01, 0x01, 0x0C, 0x56, 0x34, 0x12, 0x84, 0x05, 0x98, 0x00, 0x8C, 0xFE, 0xFC, 0xB9, 0x72, 0x34, 0x12, 0x34, 0x12, 0x10, 0x10, 0xC1, 0x12, 0x34, 0x10, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x34, 0x12, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x78, 0x56, 0x1D, 0xB8}; // CRC incorrect
    x3d_rm_register_data_t data = {
            .retry_cnt = 0,
    };
    int result = x3d_rm_parse_read_reg_resp(tx_buffer, rx_buffer, &data);
    assert(result == 0);
    assert(data.transfer_ack == 0x1234);
    assert(data.target_ack == 0x1010);
    assert(data.register_high == 0x12);
    assert(data.register_low == 0x34);
    assert(data.retry_cnt == 0x72);
    assert(data.data[0] == 0);
    assert(data.data[1] == 0);
    assert(data.data[2] == 0);
    assert(data.data[3] == 0);
    assert(data.data[4] == 0x1234);
    assert(data.data[5] == 0);
    assert(data.data[6] == 0);
    assert(data.data[7] == 0);
    assert(data.data[8] == 0);
    assert(data.data[9] == 0);
    assert(data.data[10] == 0);
    assert(data.data[11] == 0);
    assert(data.data[12] == 0x5678);
}

static uint8_t register_action(const uint8_t *buffer)
{
    int payload = X3D_IDX_HEADER_LEN + (buffer[X3D_IDX_HEADER_LEN] & X3D_HEADER_LENGTH_MASK);
    return buffer[payload + X3D_RM_IDX_PAYLOAD_ACTION];
}

void test_x3d_rm_register_actions(void)
{
    x3d_context_t ctx = {.device_id = 0x123456};
    x3d_rm_target_data_t target = {.network = 0x84, .transfer = 0xffff};
    uint8_t buffer[X3D_MAX_PKT_SIZE];

    for (int slot = 0; slot < 16; slot++)
    {
        target.target = 1u << slot;
        int result = x3d_rm_read_reg_req(buffer, &ctx, &target, 0x12, 0x34);
        assert(result == 0);
        assert(register_action(buffer) == ((slot << 4) | 0x01));

        result = x3d_rm_write_reg_single_req(buffer, &ctx, &target, 0x12, 0x34, 0xaabb);
        assert(result == 0);
        assert(register_action(buffer) == ((slot << 4) | 0x09));
    }
}

void test_x3d_rm_write_reg_single_req(void)
{
    x3d_context_t ctx = {
            .device_id = 0x123456,
            .magic_id  = 65535, // test rollover
            .msg_no    = 255,   // test rollover
    };
    x3d_rm_target_data_t target = {
            .network  = 0x84,
            .transfer = 0x1234,
            .target   = 0x1010,
    };
    uint8_t buffer[64];
    x3d_rm_write_reg_single_req(buffer, &ctx, &target, 0x12, 0x34, 0xaabb);
    assert(ctx.msg_no == 1);
    assert(ctx.magic_id == 1);
    // printCharInHexadecimal(buffer, buffer[0]);

    uint8_t test_result[] = {0x38, 0xFF, 0x01, 0x01, 0x0C, 0x56, 0x34, 0x12, 0x84, 0x05, 0x98, 0x00, 0x8C, 0xFE, 0xFC, 0xB9, 0x02, 0x34, 0x12, 0x00, 0x00, 0x10, 0x10, 0xC9, 0x12, 0x34, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xBB, 0xAA, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xBB, 0xAA, 0x81, 0xDF};
    assert(memcmp(buffer, test_result, test_result[0]) == 0);
}

void test_x3d_rm_pair_req(void)
{
    x3d_context_t ctx = {
            .device_id = 0x123456,
            .magic_id  = 65535, // test rollover
            .msg_no    = 255,   // test rollover
    };
    x3d_rm_target_data_t target = {
            .network  = 0x84,
            .transfer = 0x12FF,
            .target   = 0x1010,
    };
    x3d_rm_pair_data_t data;
    uint8_t buffer[64];
    x3d_rm_pair_req(buffer, &ctx, &target, &data);
    assert(ctx.msg_no == 1);
    assert(ctx.magic_id == 1);
    assert(data.target_device_no == 8);
    assert(data.token == 0);
    assert(data.ack_mask == 0x0100);

    uint8_t test_result[] = {0x1E, 0xFF, 0x01, 0x01, 0x0C, 0x56, 0x34, 0x12, 0x84, 0x85, 0x98, 0x00, 0x8C, 0xFE, 0xFC, 0x39, 0x04, 0xFF, 0x12, 0x00, 0x00, 0x1F, 0xFF, 0x08, 0x00, 0x00, 0x00, 0xE0, 0xC4, 0x69};
    assert(memcmp(buffer, test_result, test_result[0]) == 0);
}

void test_x3d_rm_pair_ack_req(void)
{
    x3d_context_t ctx = {
            .device_id = 0x123456,
            .magic_id  = 65535, // test rollover
            .msg_no    = 255,   // test rollover
    };
    x3d_rm_target_data_t target = {
            .network  = 0x84,
            .transfer = 0x12FF,
            .target   = 0x1010,
    };
    x3d_rm_pair_data_t data = {
            .token = 1234,
    };
    uint8_t buffer[64];
    x3d_rm_pair_ack_req(buffer, &ctx, &target, &data);
    assert(ctx.msg_no == 1);
    assert(ctx.magic_id == 1);
    assert(data.target_device_no == 8);
    assert(data.token == 1234);
    assert(data.ack_mask == 0x0100);
    printCharInHexadecimal(buffer, buffer[0]);

    uint8_t test_result[] = {0x1E, 0xFF, 0x01, 0x01, 0x0C, 0x56, 0x34, 0x12, 0x84, 0x85, 0x98, 0x00, 0x8C, 0xFE, 0xFC, 0x39, 0x04, 0xFF, 0x12, 0x00, 0x00, 0x1F, 0xFF, 0x08, 0x00, 0xD2, 0x04, 0xE5, 0x53, 0xFC};
    assert(memcmp(buffer, test_result, test_result[0]) == 0);
}

int main(void)
{
    test_x3d_rm_temp_req();
    test_x3d_rm_read_reg_req();
    test_x3d_rm_parse_read_reg_resp();
    test_x3d_rm_register_actions();
    test_x3d_rm_write_reg_single_req();
    test_x3d_rm_pair_req();
    test_x3d_rm_pair_ack_req();
    return 0;
}

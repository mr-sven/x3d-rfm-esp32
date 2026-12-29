#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct
{
    uint16_t device_mask;
    int profile_list[16];
} x3d_rm_net_t;

extern const char *x3d_profile_list[];
extern const size_t x3d_profile_count;

extern size_t x3d_rm_net_count;
extern x3d_rm_net_t *x3d_rm_net_list;

bool x3d_handler_rm_net_valid(uint8_t network);

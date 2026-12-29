
#include "x3d_handler.h"

const char *x3d_profile_list[] = {
        "thermic",
        "thermicES",
        "shThermic",
        "temperature",
        "shutter",
        "shutterBrushless",
        "shutterActivHome",
        "shutterProjected",
        "light",
        "alarm",
        "sensor",
        "meter",
        "meterOnDemand",
        "meter_TyWatt5200",
        "meter_TyWatt5300",
        "rt2012_meas",
        "rt2012",
        "rt2012_noOutTemp",
        "pod",
        "multi",
        "generic",
        "detector",
        "remote",
        "minor1000",
        "typassAtl",
        "typassSaunier",
        "x3d_th",
        "x3d_meter",
        "podBelM",
        "emic",
        "diag",
        "gen",
        "opening",
        "boilerDrive",
        "controller",
        "unknown",
};
const size_t x3d_profile_count = sizeof(x3d_profile_list) / sizeof(x3d_profile_list[0]);
size_t x3d_rm_net_count        = 0;
x3d_rm_net_t *x3d_rm_net_list  = NULL;

bool x3d_handler_rm_net_valid(uint8_t network)
{
    if (x3d_rm_net_count == 0 || network < 4 || network > 13)
    {
        return false;
    }
    network -= 4;
    return network < x3d_rm_net_count;
}

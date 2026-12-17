# Delta Dore Tydom Home

## Ids

* mainVersionSW 03.04.15
* mainVersionHW 00.00.01
* mainId 6700116
* mainReference 25170010
* keyVersionSW 01.05.13
* keyVersionHW 00.00.01
* keyVersionStack 04.00.50
* keyReference 25170020
* zigbeeVersionSW 01.00.05
* zigbeeReference 25170030
* bootReference P25170011
* bootVersion 01.00.09

## Observed behaviour

Installation with mainVersionSW 03.27.34, 7 heating zones made of [Tybox 5101](Tybox_5101.md) thermostats
and [RF 4890](RF_4890.md) receivers. Captured with a listen-only RFM69 receiver.

### Periodic polling

The Tydom polls all zones roughly every 10 seconds, alternating two reads:

* `16 11` (current target temp and status)
* `16 41` (on / off state)

Transfer and target slots are `7f00` (all 7 zones), action `61` (read, 6 additional data slots):

```
04 7f00 0000 7f00 61 1611 0000 0000 0000 0000 0000 0000 0000 0000
```

Every zone answers in its slot (counting byte `10` .. `16`). Example of a complete answer to `16 11`,
matching the setpoints shown in the Tydom app (13, 13, 13.5, 18.5, 10.5, 13.5, 18.5 °C):

```
1a00 1a00 1b00 2500 1500 1b00 2500
```

Answer to `16 41` on all zones: `0100`.

During a heat demand on one zone (setpoint 25 °C, room 21.4 °C, observed for 3 minutes), its `16 11` answer was
`3200`: the status byte stayed `00`, the heater flag `0x10` was never set.

### Setpoint change from the app / API

The Tydom writes register `16 31` about 45 ms after the request, to the single target zone.
The data is the setpoint in 0.5 °C steps followed by `07`, which is not one of the documented mode values.

Zone 0, 14.0 °C:

```
04 7f00 0000 0100 09 1631 0000 1c07
```

Zone 5, 14.0 °C (one empty data slot per lower zone):

```
04 7f00 0000 2000 59 1631 0000 0000 0000 0000 0000 0000 1c07
```

The thermostat display follows the new setpoint.

### Local API

The room temperatures exposed by the local API change only once every 20 minutes, for all zones at the same
second, and they are the last values received from each thermostat. As the thermostats send it every 5 minutes,
the value seen through the API can be up to about 25 minutes old. Setpoint changes are visible within seconds.

### Administrative device id

The Tydom Home also sends `msgType 0x00` messages with a second device id, as described for the Tydom 1.0. They use
the same rolling message number as the main id (one was seen about 1 s after a setpoint write).

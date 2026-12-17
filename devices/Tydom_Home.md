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

Every zone answers in its slot (counting byte `10` .. `16`). The devices answering are the **RF 4890 receivers**,
not the battery powered thermostats: all answers are received at similar levels (-68 to -85 dBm, the receivers are
grouped in the electrical panel), while the thermostats are received at -36 to -75 dBm depending on the room
(the thermostat received at -36 dBm answers at -85 dBm). Example of a complete answer to `16 11`,
matching the setpoints shown in the Tydom app (13, 13, 13.5, 18.5, 10.5, 13.5, 18.5 °C):

```
1a00 1a00 1b00 2500 1500 1b00 2500
```

Answer to `16 41` on all zones: `0100`.

### Room temperature read (every 20 minutes)

Every 20 minutes the Tydom reads register `15 11` (room temperature) of all zones:

```
04 7f00 0000 7f00 61 1511 0000 0000 0000 0000 0000 0000 0000 0000
```

Complete answer, in 1/100 °C, exactly the values exposed by the Tydom API right after (21.20, 18.92, 19.88, 19.51,
17.29, 21.26, 18.83 °C):

```
36 7f00 7f00 7f00 61 1511 7f00 4808 6407 c407 9f07 c106 4e08 5b07
```

It is the only read of `15 11` in 15 minutes of capture (113 reads of `16 11` / `16 41`). The receivers answer with
the last temperature broadcast by their thermostat (see [Tybox 5101](Tybox_5101.md)), so the Tydom does not use
the thermostat broadcasts it could hear directly.

During a heat demand on one zone (setpoint 25 °C, room 21.4 °C, observed for 3 minutes), its `16 11` answer was
`3200`: the status byte stayed `00`, the heater flag `0x10` was never set.

### Setpoint change from the app / API

The Tydom writes register `16 31` about 45 ms after the request, to the receiver of the single target zone.
The data is the setpoint in 0.5 °C steps followed by `07`, which is not one of the documented mode values.

Zone 0, 14.0 °C:

```
04 7f00 0000 0100 09 1631 0000 1c07
```

Zone 5, 14.0 °C (one empty data slot per lower zone):

```
04 7f00 0000 2000 59 1631 0000 0000 0000 0000 0000 0000 1c07
```

The thermostat display follows the new setpoint: when it is woken up, the thermostat reads `16 11` from its receiver.

### Local API

The room temperatures exposed by the local API change only once every 20 minutes, for all zones at the same
second: they come from the `15 11` read above. As the thermostats send it to their receiver every 5 minutes, the
value seen through the API can be up to about 25 minutes old. Setpoint changes are visible within seconds.

### Administrative device id

The Tydom Home also sends `msgType 0x00` messages with a second device id, as described for the Tydom 1.0. They use
the same rolling message number as the main id (one was seen about 1 s after a setpoint write).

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

### Zone off / on from the app / API

Off is a write of `16 31` with `ff 01`, on is `ff 00` (zone 5):

```
04 7f00 0000 2000 59 1631 0000 0000 0000 0000 0000 0000 ff01
04 7f00 0000 2000 59 1631 0000 0000 0000 0000 0000 0000 ff00
```

While the zone is off, its `16 11` answer is `f521` (status flag `0x20`, the setpoint byte reads `f5`).
After `ff 00` it is back to `<setpoint x 2> 00`: the receiver keeps the setpoint.

### Timed setpoint (override) from the app

Setting a setpoint "for 1 h" on zone 0 writes the setpoint with `0f` instead of `07`, then the duration in minutes
to register `16 61` (little endian, `3c 00` = 60 min):

```
04 5f00 0000 0100 09 1631 0000 1a0f     13.0 °C, timed
04 5f00 0000 0100 09 1661 0000 3c00     60 minutes
```

Right after each write, and then **every minute** while an override is running, the Tydom reads `16 61` of all
zones. The value is counted down by the receiver itself (15.5 °C for 30 min: `1e00`, `1d00`, `1c00`, `1b00`,
`1a00`, `1900`, one step per minute; the same values are read by a second controller).
While the override runs, `16 11` answers `<setpoint x 2> 08` (status flag `0x08`).

Changing the value during the override writes `16 31` = `<setpoint x 2> 0f` and `16 61` again.
"Cancel the timer" in the app writes `16 61` = `ff ff` and `16 31` = `<setpoint x 2> 0f`: the override setpoint
stays, without end (`16 11` keeps the `0x08` flag, `16 61` reads `ffff`). Removing a zone that had an override
first wrote `16 61` = `00 00`.

At the end of the override (last read `0100`, one minute later) the receiver goes back by itself to the previous
setpoint (13.0 °C here): `16 11` reads `1a 00` again (flag `0x08` cleared). The Tydom writes nothing, it only stops
reading `16 61`. So a timed override keeps working without the Tydom.

### App buttons of a heating zone

"Locate" sends a message of type `03` (not seen otherwise), twice about 1 s apart, with the zone number in the
payload (`00` = zone 0, `04` = zone 4). The LED of the receiver blinks, it does not answer:

```
04 5f00 0000 00ff 00 04 e0ff     zone 0
04 5f00 0000 00ff 04 04 e0ff     zone 4
```

"Association mode" writes `14 01` = `00 00` to the receiver of the zone, which then blinks in pairing mode, as
if its button had been pressed for 3 s (seen twice, identical):

```
04 5f00 0000 0100 09 1401 0000 0000
```

"Anticipation" (on / off) sends nothing over the air: it is handled by the Tydom.

### "Update" of a device in the app

Reads `16 01` of the selected slot only (action `51`, target `2000`); the RF 4890 answers `0101`.
The network parameters page of the app shows, for that receiver: protocol X3D, profile `thermic`, network 0,
slot 5. So the network byte `0x80` of the Tydom Home frames is `0x80 | 0` (network 0).

### Removing and adding a receiver in the app

Removing the RF 4890 of zone 5 sends a reset of that slot (action `00`, register `e0 00`, no data slot), as in
`x3d_set_unpair_device`:

```
04 7f00 0000 2000 00 e000 0000
```

The following polls use the transfer mask `5f00` (slot 5 left out).

Adding it again (receiver button pressed 3 s, then "add RF 4890" in the app) is the pairing described in
`x3d_rm.c`: message type `02`, header status `85 98 00` instead of `05 98 00`.

```
04 5f00 0000 1fff 05 00 0000 e0 0000000000000000     Tydom: open, slot 5, state e0
45 5f00 2000 1fff 05 00 1af3 e0 0000000000000000     receiver (pass 4, slot 5), 0.7 s later: ack 2000 + token
04 5f00 0000 1fff 05 00 1af3 e5 0000000000000000     Tydom: token sent back, state e5
45 5f00 2000 1fff 05 00 1af3 e5 0000000000000000     receiver: confirmed
```

Differences with `x3d_rm_pair_req`: the slot byte has no `0x10` flag for this odd slot (5) although other devices
are paired, and the payload is 20 bytes long (8 trailing zero bytes). Right after, the Tydom keeps pairing open on
the next free slot (7, transfer `7f00`) for about 15 s (3 messages, nobody answers), then reads `16 01` of the new
receiver (answer `0101`). The thermostat association is not affected. The receiver got the same slot, but the Tydom
API exposes it as a new device (new id).

### Anti-replay counter

The magic ids of the Tydom Home and of the Tybox 5101 decode with `dec_magic_id` of x3d-lib-2 to a counter that
increases by one for every new message of that device (copies keep the same value).

### Local API

The room temperatures exposed by the local API change only once every 20 minutes, for all zones at the same
second: they come from the `15 11` read above. As the thermostats send it to their receiver every 5 minutes, the
value seen through the API can be up to about 25 minutes old. Setpoint changes are visible within seconds.

### Administrative device id

The Tydom Home also sends `msgType 0x00` messages with a second device id, as described for the Tydom 1.0. They use
the same rolling message number as the main id (one was seen about 1 s after a setpoint write).

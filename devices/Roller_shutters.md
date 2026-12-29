# X3D roller shutters

These observations cover seven roller shutters in one installation with a Tydom 1.0.
The exact motor and receiver models are unknown. We first observed Tydom traffic,
then tested an independently paired controller using a Heltec WiFi LoRa 32 V3.4
(ESP32-S3), an external RFM69HW and separate test firmware.

## Registers

Register addresses below are in transmission order. Each slot contains a
little-endian 16-bit word. Examples show the low byte first, in hex.

| Register | Operation | Observed behaviour |
| --- | --- | --- |
| `10 11` | Read | In both Tydom group responses and independent reads, the low byte reports opening from 0% (closed) to 100% (open). |
| `10 21` | Write | Tydom sent `55 65` for 85% and `64 65` for 100%. The low byte is the requested opening percentage in these examples. |
| `14 01` | Write | Tydom wrote `00 00` to the selected, already paired shutter when entering [association mode](../X3D-Protocol.md#register-14-01). |

The independent controller used `65` as the high byte for the nonzero requests
below and `00 00` for closing. An earlier capture on the gateway's internal
serial link also showed `64 64` for opening. The meaning of the high byte
is still unclear.

## Matching a position to a shutter

Slot numbers are zero-based and specific to the controller's network. The same
shutter occupied different slots on the two controllers. Map each one separately.

Two examples using the [standard message layout](../X3D-Protocol.md#message-payload-msgtype-0x01-standard-message) illustrate the difference.

| Operation | Target mask | Mask on air | Action | Data words |
| --- | --- | --- | --- | --- |
| Read slots 0 to 6 | `0x007f` | `7f 00` | `61` | Seven, one per slot |
| Write to slot 2 only | `0x0004` | `04 00` | `29` | Two unused words followed by the value for slot 2 |

For a matching read response, check the target acknowledgement bit for each
slot before using its word. A transfer acknowledgement indicates forwarding.
A zero word without a target acknowledgement does not establish that the
shutter is closed. A write acknowledgement can arrive while the shutter is
still moving. Read `10 11` again after it stops to determine the final position.

## Results with the independent controller

Each shutter started fully open for its individual lowering test. Three
subsequent group readings agreed in each case. Only the targeted slot changed.

| Requested opening | Reported opening | Shutters tested |
| ---: | ---: | ---: |
| 60% | 59% | 1 |
| 70% | 69% | 3 |
| 80% | 79% | 1 |
| 85% | 84% | 2 |

All seven shutters subsequently reported 100% after individual requests to
reopen. In one case the controller could not confirm the write acknowledgement,
but two separate group reads confirmed 100% without resending the command.

The one-point difference was consistent across these seven partial movements.
The sample is too small to justify adding a fixed offset to commands.

## Group writes to `10 21`

We closed and reopened four groups with the independent controller. Each
movement took one write transaction for the whole group (five radio copies
of the same request). We used `00 00` to close and `64 65` to open each
selected slot.

| Selected slots | Target mask | Action | Data words |
| --- | --- | --- | --- |
| 1 and 2 | `0x0006` | `29` | 3 |
| 4 to 6 | `0x0070` | `69` | 7 |
| 0 to 3 | `0x000f` | `39` | 4 |
| 0 to 6 | `0x007f` | `69` | 7 |

The highest selected slot determines the number of words. For example, to
open slots 4 to 6 we sent four unused zero words followed by three `64 65`
words. The mask selects which shutters act, even when every word is zero.

After each of the eight writes, two consecutive reads of `10 11` agreed on
the final positions. Every selected shutter reported 0% after closing and
100% after reopening. Unselected shutters stayed at 100% in every read.
During the seven-shutter close, one read already showed four shutters at
0% while the other three still reported 31–32%. We did not measure start
times.

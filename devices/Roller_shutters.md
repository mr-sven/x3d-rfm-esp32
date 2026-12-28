# X3D roller shutters

These observations cover seven roller shutters in one installation with a Tydom 1.0.
The exact motor and receiver models are unknown. We first observed Tydom traffic,
then tested an independently paired controller using a Heltec WiFi LoRa 32 V3.2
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
below. In a separate test, `00 00` closed one shutter. An earlier capture on
the gateway's internal serial link also showed `64 64` for opening. The meaning
of the high byte is still unclear.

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

# Delta Dore Tybox 5101

Battery powered room thermostat (2 x AAA), three buttons (`-`, `mode`, `+`), used with an
[RF 4890](RF_4890.md) receiver and a [Tydom Home](Tydom_Home.md).

## Room temperature

The thermostat sends its room temperature every 5 minutes, with a very stable period (same second, every
5 minutes), in the message header:

```
                       |- header payload -|
0f <id> 00 05 98 08 00 <temp LE> <magic> <cksum>
```

Example: `05 98 08 00 64 07` = 0x0764 = 18.92 °C.

The receiver keeps the last value: the Tydom reads it from the receiver (register `15 11`) every 20 minutes,
see [Tydom Home](Tydom_Home.md).

## Setpoint change with the buttons

The first press only wakes the display up. At that moment the thermostat reads three registers of slot 0
(target `0100`) and gets an answer each time:

| register | answer |
|----------|--------|
| `16 01`  | `0101` |
| `16 41`  | `0100` |
| `16 11`  | `<setpoint x 2> 00` |

The new setpoint is not sent on every press: it is written (`16 31`, data `<setpoint x 2> 07`) after about 2 seconds
without any press. Three slow presses from 13.5 °C to 15 °C produced a single write of 15.0 °C; an intermediate
value is only sent when the pause between two presses is long enough. A read of `16 11` follows the write.

```
04 0100 0000 0100 09 1631 0000 1e07
```

The setpoint shown by the Tydom API follows within a few seconds (1.6 to 11 s measured).

## Off / on with the `mode` key

The `mode` key toggles the zone off / on (display `OFF` / `On`). Each toggle writes `16 41` = `3907`, then `16 31`:

```
04 0100 0000 0100 09 1641 0000 3907
04 0100 0000 0100 09 1631 0000 ff01     off
04 0100 0000 0100 09 1631 0000 ff00     on
```

The `16 41` answer read by the Tydom stays `0100`. The thermostat itself keeps no state: the receiver does,
which is why it reads `16 01`, `16 41` and `16 11` each time a key wakes it up.

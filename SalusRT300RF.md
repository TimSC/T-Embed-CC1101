# Salus RT300RF receive protocol

**The rtl_433 project's `SalusRT300RF.conf` was the basis for this work.** It provided the receive frequency, preamble, and field offsets that guided our capture and analysis. [rtl_433 SalusRT300RF configuration](https://github.com/merbanan/rtl_433/blob/master/conf/SalusRT300RF.conf)

Clocked captures from one Salus RT300RF thermostat confirmed the published preamble and heat request field. The decoder labels the first payload byte `id`. Changing the thermostat's RF address jumpers changed bits in the third byte while the first byte stayed fixed. The heat request indicates what the thermostat asked for. The boiler’s actual firing state is outside the scope of the capture.

## Confirmed frame fields

Search the recovered bit stream for the 24-bit preamble `0xAAAAAA`, transmitted as `101010101010101010101010`. Read the payload MSB first, with bit 0 immediately after the preamble. Several clean captures showed a 25-bit alternating run that started with `0`. Its final 24 bits matched the preamble and gave the expected payload alignment.

| Payload bits | Field | Observed value |
| --- | --- | --- |
| 0–7 | Field labeled `id` by the active rtl_433 decoder | `0x2D` (45) for all tested jumper settings |
| 0–15 | Alternate ID extraction in the commented rtl_433 example | `0x2DD4` for all tested jumper settings |
| 16 | RF address jumper 1 | `0` connected, `1` disconnected |
| 17 | RF address jumper 2 | `0` connected, `1` disconnected |
| 18 | RF address jumper 3 | `0` connected, `1` disconnected |
| 19 | RF address jumper 4 | `0` connected, `1` disconnected |
| 20 | RF address jumper 5 | `0` connected, `1` disconnected |
| 28–31 | Heat request | `1` for ON, `2` for OFF |

With all jumpers connected, the first four payload bytes were `2D D4 00 01` for ON and `2D D4 00 02` for OFF. Four ON repeats and three OFF repeats in that labeled 2,400-baud capture matched the exact preamble, this prefix, and the expected heat field.

For a receive decoder, match the preamble, extract the desired fields, and accept the observed heat values `1` and `2`. Requiring two matching repeats before reporting a state change helps reject occasional corrupted captures.

## Trailing bytes and frame boundary

An offline comparison aligned the clocked captures on the exact preamble and selected frames with the expected first four payload bytes for the labeled state and jumper setting. The next two bytes showed a recurring pattern. The fifth payload byte often equaled the bitwise OR of the third byte (address) and fourth byte (heat status). The sixth byte often read `0x5A` across both states and multiple jumper settings. For example, repeated all-connected captures yielded `2D D4 00 01 01 5A` for ON and `2D D4 00 02 02 5A` for OFF.

Some reads differed in these bytes, and bits after `0x5A` varied across repeats. Several exact preambles were 120 clocked bits apart, about 50 ms at 2,400 baud. This measures the repeat interval, including any inter-frame gap. The observations support a six-byte payload candidate. They leave the precise end of transmission, the role of `0x5A`, and any receiver validation unverified.

## RF address jumpers

Record jumper positions in order 1–5, with `1` for connected and `0` for disconnected. Salus calls these jumpers the RF address code. Single-jumper captures map all five positions to the top five bits of the third payload byte. [Salus RT300RF address-code instructions](https://support.salus-tech.com/portal/en/kb/articles/rt300rf-and-rt500rf-q-a-3-6-2021-2)

| Jumpers 1–5 | Third payload byte | Changed bit from baseline |
| --- | --- | --- |
| `11111` | `0x00` | Baseline |
| `01111` | `0x80` | 16 |
| `10111` | `0x40` | 17 |
| `11011` | `0x20` | 18 |
| `11101` | `0x10` | 19 |
| `11110` | `0x08` | 20 |

For jumper 4, two ON candidates and two OFF candidates with the expected heat field contained `0x10` in the third byte. Only one of those candidates also matched both baseline prefix bytes. These tests used one transmitter. Comparison with a second transmitter is needed to determine whether `0x2D` or `0x2DD4` identifies the individual unit or has another role.

## Reproducing the capture on the T-Embed-CC1101

Open **Sub-G** and connect the USB serial monitor at **115200 baud**. Enter these commands one per line.

```text
freq 868.286
bw 81.3
baud 2400
dev 10
sniff-fsk-clock
```

This selects **868.286 MHz**, an **81.3 kHz** receive filter, and a **2,400-baud** radio setting. The **10 kHz** deviation request programmed **9.521 kHz** on the CC1101. That is the receiver’s expected deviation. The transmitter’s actual deviation was not measured.

A later on-air test of the T-Embed transmit path showed the boiler accepts frames transmitted with a **20 kHz** deviation setting, while **10 kHz** was not accepted. The Salus TX default deviation is **20 kHz**; the value remains adjustable from the device under **TX settings**.

Change the thermostat setpoint to request heat and then cancel it, and keep the two captures labeled. Each capture prints a summary followed by `FSK_BITS offset=… bits=…` rows. Concatenate the rows by offset within each summary. The diagnostic re-arms after printing. Send `rx` to stop.

## Timing and receiver observations

The published rtl_433 config uses an **833 µs** FSK PCM bit period and a **16 ms** reset gap. On this CC1101, the tested **1,200-baud** clocked capture yielded no exact preamble. The **2,400-baud** setting recovered both the published preamble and the documented fields. This establishes a working receiver configuration for this setup. It does not establish why the rates differ or whether other RT300RF units behave the same way.

The thermostat repeated transmissions roughly every **50 ms**, with carrier-high periods around **31 ms** in the asynchronous captures. The asynchronous data also showed a state-dependent low interval around **7.22 ms** for ON and **6.78 ms** for OFF, followed by a short high pulse and another low interval around **3 ms**. These timing observations helped locate repeated bursts. The clocked frame fields are the basis for the confirmed decode.

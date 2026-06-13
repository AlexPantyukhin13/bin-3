# Nixie Dot Command Protocol

Target chip: CH32V003F4P6
Transport: SPI slave
Framing: miniHDLC (CRC-CCITT-16)

---

## Frame format

Every command is wrapped in a miniHDLC frame:

```
7E  [CMD]  [PARAM?]  [CRC_LO]  [CRC_HI]  7E
```

- `CMD` — 1 byte, always present  
- `PARAM` — 1 byte, only for PWM and SET_BREATHE_SPEED commands  
- CRC bytes are appended automatically by `minihdlc_send_frame()`

---

## Command byte encoding

The command byte is split into two nibbles:

```
 7   6   5   4   3   2   1   0
[  TARGET nibble  ][  ACTION nibble ]
```

| Target nibble | Meaning |
|---------------|---------|
| `0x1_`        | Left dot only |
| `0x2_`        | Right dot only |
| `0x3_`        | Both dots |
| `0x4_`        | Global (no target) |

| Action nibble | Meaning |
|---------------|---------|
| `_0`          | OFF |
| `_1`          | ON (full brightness) |
| `_2`          | PWM — set brightness, requires PARAM byte |
| `_3`          | BREATHE — start breathe animation |

---

## Command table

| CMD  | PARAM   | Description |
|------|---------|-------------|
| `0x10` | —     | Left OFF |
| `0x11` | —     | Left ON |
| `0x12` | 1–100 | Left PWM — set brightness |
| `0x13` | —     | Left BREATHE |
| `0x20` | —     | Right OFF |
| `0x21` | —     | Right ON |
| `0x22` | 1–100 | Right PWM — set brightness |
| `0x23` | —     | Right BREATHE |
| `0x30` | —     | Both OFF |
| `0x31` | —     | Both ON |
| `0x32` | 1–100 | Both PWM — set brightness |
| `0x33` | —     | Both BREATHE |
| `0x40` | 1–10  | Set breathe speed (global) |

---

## Parameter details

### PWM brightness (PARAM for `0x12`, `0x22`, `0x32`)

- Range: `1` (minimum visible) to `100` (full brightness)  
- Values outside 1–100 are clamped  
- Internally mapped through `gamma_correction_values[]` for perceptually linear steps

### Breathe speed (PARAM for `0x40`)

- Range: `1` (slowest) to `10` (fastest)  
- Default: `5`  
- Affects both dots when they are in breathe mode  
- Values outside 1–10 are clamped

---

## Responses (ACK/NAK)

After every received frame the slave queues an HDLC reply in its SPI TX
buffer; the master clocks it out with a follow-up transfer of dummy bytes.

```
7E  [RESP]  [CMD]  [CRC_LO]  [CRC_HI]  7E
```

| RESP | Meaning |
|------|---------|
| `0x06` (ACK) | Command accepted and executed; `CMD` echoes the command byte |
| `0x15` (NAK) | Unknown command or wrong frame length; `CMD` echoes the offending byte |

Frames with bad CRC are dropped by miniHDLC before dispatch — no reply is
sent (the master sees only `0x00` fill).

---

## Behaviour rules

- `ON` (`_1`) is equivalent to `PWM 100` — it sets full brightness and exits breathe mode  
- `OFF` (`_0`) sets brightness to 0 and exits breathe mode  
- `PWM` (`_2`) sets a fixed brightness and exits breathe mode  
- `BREATHE` (`_3`) starts the breathe animation from the current brightness  
- Sending a new command to one dot does not affect the other  
- `SET_BREATHE_SPEED` (`0x40`) takes effect on the next breathe cycle step

---

## Examples

Turn left dot on:
```
7E  11  [CRC_LO]  [CRC_HI]  7E
```

Set right dot to 50% brightness:
```
7E  22  32  [CRC_LO]  [CRC_HI]  7E
```
*(param `0x32` = 50 decimal — the brightness value, not a command byte)*

Start breathe on both dots:
```
7E  33  [CRC_LO]  [CRC_HI]  7E
```

Set breathe speed to 8:
```
7E  40  08  [CRC_LO]  [CRC_HI]  7E
```

Turn both dots off:
```
7E  30  [CRC_LO]  [CRC_HI]  7E
```

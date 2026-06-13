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
| `_4`          | JUMP — crossfade a point of light between both dots (both target only) |
| `_5`          | ANTIPOISON — timed full-brightness cathode cleanse (both target only) |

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
| `0x34` | —     | Both JUMP — light crossfades L↔R, starting on the left |
| `0x35` | —     | Both ANTIPOISON — both dots full ~30 s, then off (de-poison) |
| `0x40` | 1–10  | Set breathe/jump speed (global) |

---

## Parameter details

### PWM brightness (PARAM for `0x12`, `0x22`, `0x32`)

- Range: `1` (minimum visible) to `100` (full brightness)  
- Values outside 1–100 are clamped  
- Internally mapped through `gamma_correction_values[]` for perceptually linear steps

### Breathe / jump speed (PARAM for `0x40`)

- Range: `1` (slowest) to `10` (fastest)  
- Default: `5`  
- Affects both dots when they are in breathe mode, and paces the JUMP crossfade  
- Values outside 1–10 are clamped

### Jump (`0x34`)

- Takes no PARAM (length must be 1)  
- A single point of light crossfades smoothly back and forth between the two
  dots; the active dot reaches full brightness while the other is dark  
- Always starts on the **left** dot and first moves left → right  
- Movement speed is the global animation speed set with `0x40` (1–10)  
- Coordinated, two-dot mode: any per-dot command (`0x1x`/`0x2x`) or `Both
  OFF/ON/PWM/BREATHE` cancels the jump

### Anti-poison (`0x35`)

- Takes no PARAM (length must be 1)  
- Holds **both** dots at full brightness for a fixed duration
  (`ANTIPOISON_DURATION_MS`, default 30 s), then switches them off
  automatically  
- Re-ionises / de-poisons the neon cathodes; counters the "dark effect" where
  a dot that has sat dark strikes dim when first turned on  
- Any other command cancels the run early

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
- `JUMP` (`0x34`) starts the L↔R crossfade from the left dot; per-dot or other
  both-dot commands cancel it  
- `ANTIPOISON` (`0x35`) drives both dots full for a fixed time then turns them
  off; any other command cancels it early  
- Sending a new command to one dot does not affect the other  
- `SET_SPEED` (`0x40`) takes effect on the next breathe/jump step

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

Set breathe/jump speed to 8:
```
7E  40  08  [CRC_LO]  [CRC_HI]  7E
```

Start the jump (light hops L↔R, starting on the left):
```
7E  34  [CRC_LO]  [CRC_HI]  7E
```

Run the anti-poison cleanse (both full ~30 s, then off):
```
7E  35  [CRC_LO]  [CRC_HI]  7E
```

Turn both dots off:
```
7E  30  [CRC_LO]  [CRC_HI]  7E
```

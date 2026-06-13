# bin-3 — Nixie Dot Controller (CH32V003F4P6)

Firmware for a **CH32V003F4P6** RISC-V microcontroller that acts as an **SPI slave**
and drives two nixie-tube decimal dots (left / right) with hardware PWM. Commands
arrive as [miniHDLC](https://github.com/mengguang/minihdlc)-framed packets over SPI,
are validated with a CRC-CCITT-16, dispatched to a small command handler, and rendered
by a non-blocking state machine that supports static brightness and a smooth "breathe"
animation.

```
SPI master ──▶ SPI1 (slave, IRQ + circular buffers)
           ──▶ miniHDLC decoder (CRC-CCITT-16)
           ──▶ command dispatcher  (see docs/commands.md)
           ──▶ nixie state machine ──▶ TIM1 PWM (left PC3, right PD2)
```

The slave acknowledges every frame it dispatches with an HDLC `ACK`/`NAK` reply,
so the host can confirm delivery rather than firing commands blindly.

---

## Features

- **SPI slave, Mode 0, 8-bit, MSB-first** — interrupt-driven with circular RX/TX buffers.
- **miniHDLC framing** with CRC-CCITT-16; corrupt frames are dropped silently.
- **ACK/NAK protocol** — the master can verify that each command was accepted and executed.
- **Two independent dots** — left and right are controlled separately or together.
- **Brightness control** — full on/off plus 1–100 % PWM, gamma-corrected for
  perceptually linear steps.
- **Breathe animation** — non-blocking, TIM2-paced, with adjustable speed (1–10).
- **UART trace** — optional per-byte / per-frame logging on PD5 (115200 8N1) for bring-up.

---

## Hardware

| Item            | Detail |
|-----------------|--------|
| MCU             | CH32V003F4P6 (RISC-V, QFN-20) |
| SPI role        | Slave on SPI1 |
| Nixie outputs   | Left dot = PC3 (TIM1_CH3), Right dot = PD2 (TIM1_CH1) |
| Debug UART      | PD5 (USART TX), 115200 8N1 |

### SPI configuration

These must match the master exactly — changing any of them without re-flashing the
master breaks communication:

| Parameter | Value |
|-----------|-------|
| Mode      | 0 (CPOL=0, CPHA=0) |
| Width     | 8-bit |
| Bit order | MSB first |
| NSS       | Active low |
| Clock     | ≤ 1 MHz (see note on signal integrity below) |

### Wiring (SPI slave pins)

| CH32V003 | Signal |
|----------|--------|
| PC1      | SPI1_NSS (CS) |
| PC5      | SPI1_SCK |
| PC7      | SPI1_MISO |
| PC6      | SPI1_MOSI |
| GND      | Common ground (required) |

> **Signal integrity matters at the slave.** A solid, short ground wire between the
> master and the CH32 — ideally twisted with SCK — is mandatory. Long jumpers, shared
> USB grounds, or a debug probe powering the board separately can create a ground loop
> that double-counts clock edges and silently corrupts frames. Mitigations: a short
> dedicated GND wire (ideally twisted with SCK), a 100–220 Ω series resistor in SCK at
> the master end, and a single power supply during operation.

---

## Repository layout

```
User/                    Application code (this is what you edit)
  main.c                 Entry point: init + SPI→HDLC→dispatch loop
  spi/                   SPI1 slave driver (IRQ + circular buffers)
  hdlc/                  miniHDLC framing + CRC-CCITT-16
  cmd/                   Command dispatcher (frame → action)
  nixie/                 PWM driver, state machine, gamma table
  circular_buffer/       Lock-free-ish ring buffer used by the SPI driver
  tick/                  1 ms system tick (TIM2) for animations
  irq_critical.h         RISC-V interrupt critical-section helpers
Core/                    WCH RISC-V core support
Peripheral/              WCH CH32V00x standard peripheral library (HAL)
Startup/                 Reset vector / startup assembly
Ld/                      Linker script
docs/                    Documentation
  commands.md            Command protocol reference
```

`Core/`, `Peripheral/`, `Startup/`, and `Ld/` are the vendor (WCH) framework files.
Application logic lives entirely under `User/`.

---

## Command protocol (summary)

Every command is one miniHDLC frame:

```
7E  [CMD]  [PARAM?]  [CRC_LO]  [CRC_HI]  7E
```

The command byte is split into a target nibble (left / right / both / global) and an
action nibble (off / on / pwm / breathe). A few representative commands:

| CMD    | PARAM  | Meaning |
|--------|--------|---------|
| `0x11` | —      | Left dot ON |
| `0x22` | 1–100  | Right dot brightness (PWM %) |
| `0x33` | —      | Both dots breathe |
| `0x40` | 1–10   | Set breathe speed |

The slave replies with `ACK` (`0x06`) or `NAK` (`0x15`), echoing the command byte.
See **[`docs/commands.md`](docs/commands.md)** for the complete table, parameter ranges, and
behaviour rules.

---

## Building & flashing

The project targets **MounRiver Studio** (the WCH RISC-V IDE) with a **WCH-LinkE**
programmer.

1. Open the project in MounRiver Studio.
2. Refresh the project tree (`F5`) so all `User/` modules are picked up.
3. **Build**.
4. **Download** to the target over WCH-LinkE.

> During SPI operation, power the CH32 board from the master's 3V3/GND and attach the
> WCH-LinkE only for flashing — a separately powered probe is a common source of
> ground-loop corruption.

---

## Host side

This firmware is the **slave**. It is exercised by two companion projects:

- **ESP32 SPI master / UART bridge** — an Arduino sketch (`spi_master_arduino.ino`,
  Wemos Lolin32 OLED) that bridges a host PC's UART to this SPI slave.
- **Python TUI client** (`bridge_client`) — an interactive client that builds HDLC
  frames, sends commands, and decodes the ACK/NAK replies.

Both live outside this repository. The wire protocol they implement is fully
documented in `docs/commands.md`, so any SPI master that speaks miniHDLC + CRC-CCITT-16 can
drive the controller.

---

## Quick bring-up checklist

1. Power and ground the CH32 from the master; flash with WCH-LinkE, then detach the probe.
2. Open the PD5 UART log (115200) — on boot the firmware prints a startup banner.
3. Send `Both ON` (`0x31`) → both dots go to full brightness, log shows `-> ACK`.
4. Send `Both PWM 50%` (`0x32`, param `0x32`) → both dots at roughly half perceived brightness.
5. Send `Both Breathe` (`0x33`) → smooth fade in/out; adjust with `Set speed` (`0x40`).
6. Send `Both OFF` (`0x30`) → dots go dark.

If a command logs `ACK` on the CH32 but the host reports no reply, the fault is on the
MISO return path only. If nothing is logged, the frame never arrived — check CS/SCK/MOSI,
ground, and CRC.

---

## License

Released under the **MIT License** — see [`LICENSE`](LICENSE). You are free to use,
modify, and redistribute this code, including in commercial projects.

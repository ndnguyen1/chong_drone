# SpeedyBee F405 V4 — Bare-Metal Firmware Learning Log

## What this document is

This is a **learning log** for a from-scratch, bare-metal firmware project on a
SpeedyBee F405 V4 flight controller. The end goal (eventually) is a custom flight
controller; the **first concrete milestone is reading the gyro**. This file records
both the *technical progress* and the *way we're learning it*, so any future session
can continue in the same style.

## How we're doing this (teaching approach — please preserve this)

This is a **guided learning exercise, not a code-delivery task.** The working
agreement is:

- **Do NOT hand over finished code or answers.** Claude acts as a *teacher/mentor*,
  not a code generator. The learner writes every line themselves.
- **Teach from first principles**, assuming no prior knowledge — build intuition
  *before* syntax. Use analogies (e.g. flash = printed textbook, RAM = whiteboard).
- **Go one concept at a time**, in digestible "lessons," and **pause to check
  understanding** with small questions before moving on.
- **Socratic style:** ask the learner to reason, predict, and answer in their own
  words. Correct misconceptions gently and specifically.
- When pointing at a file, teach the learner *how to find/derive* the answer
  themselves (e.g. how to read a startup file to discover the linker contract) rather
  than just stating it.
- The learner is an **electrical engineer** — leverage that (clocks, buses, signals,
  registers are familiar territory; register-level programming = "applied EE").

If picking this up fresh: keep this tone. The learner explicitly asked for it.

## Hardware facts established

- **MCU:** STM32F405RGT6 — ARM Cortex-M4, 1 MB flash, 128 KB main SRAM (+64 KB CCM,
  left alone for now).
- **Flash:** origin `0x08000000`, length `1024K` (confirmed from the DFU device
  descriptor: `04*016Kg,01*064Kg,07*128Kg` = 1 MB).
- **RAM:** origin `0x20000000`, length `128K`.
- **Gyro:** likely ICM-42688-P (some units shipped BMI270). *To be confirmed at
  Rung 6 by reading the WHO_AM_I register* — don't assume.
- **Gyro connection:** SPI (find exact bus + pins from the schematic / Betaflight
  `SPEEDYBEEF405V4` target config at Rung 3).

## Tooling / environment

- **Host:** macOS. Compiler: `arm-none-eabi-gcc` (bare-metal ARM toolchain).
- **Flashing:** USB-only (no ST-Link yet) → **DFU via `dfu-util`**.
  - Enter bootloader: hold BOOT while plugging in USB.
  - Verify: `dfu-util -l` shows `[0483:df11]`, `alt=0` = `@Internal Flash /0x08000000`.
  - Flash: `dfu-util -a 0 -s 0x08000000:leave -D firmware.bin`
  - Note: this overwrites the stock Betaflight (reversible via Betaflight Configurator).
- **No SWD debugger** → no gdb halt/inspect. At Rung 1, "seeing values" will need a
  **USB-TTL serial adapter** (~$5) for UART output. Worth ordering now. (Not needed
  for blinky — the LED is the output.)
- **Abstraction level chosen: CMSIS** (register-name headers + ST startup file),
  NOT HAL/LL. Learner writes all peripheral logic directly against registers.

## The roadmap (the "rung ladder")

Each rung is independently verifiable; don't advance until the current one works.

- **Rung 0 — Toolchain + blinky** ← *currently here*
- Rung 1 — A way to see values (UART → USB-TTL serial)
- Rung 2 — Clock setup (PLL, know the crystal freq)
- Rung 3 — Read the hardware on paper (gyro chip, SPI bus + pins, datasheet)
- Rung 4 — GPIO + SPI peripheral init (CPOL/CPHA, clock speed, CS as GPIO)
- Rung 5 — Send/receive one SPI byte (prove the plumbing)
- Rung 6 — **Read WHO_AM_I** 🎯 (proves the whole chain; confirms the chip)
- Rung 7 — Wake + configure the gyro (power mgmt, full-scale range)
- Rung 8 — Read the X/Y/Z data registers (burst read, signed 16-bit)
- Rung 9 — Convert raw → °/s and sanity-check (still ≈ 0, rotate → spikes)

## Rung 0 progress

Sub-steps: 0a toolchain → 0b anatomy/CMSIS → 0c find LED pin → 0d blink logic →
0e build → 0f flash → 0g verify.

**Done:**
- DFU flashing path verified (`dfu-util -l` sees the board in bootloader mode).
- CMSIS files gathered into `controller/CMSIS/Include/` (core + device headers).
- Missing files copied in from the full STM32CubeF4 package
  (`/Users/miffy/chong_drone/STM32CubeF4/`): `system_stm32f4xx.h`,
  `system_stm32f4xx.c`, `startup_stm32f405xx.s`.

**In progress:** writing the **linker script** (`linker.ld`) — see lessons below.

**Still to write (learner's own files):** `linker.ld`, `main.c`, `Makefile`.

## Project file layout

```
controller/
├── CMSIS/Include/          ← ARM core + STM32F4 device headers (incl. system_stm32f4xx.h)
├── startup_stm32f405xx.s   ← vector table / reset handler (from CMSIS, GCC variant)
├── system_stm32f4xx.c      ← SystemInit()
├── main.c                  ← learner writes (blink logic)
├── linker.ld               ← learner writes (memory map) — NEXT
├── Makefile                ← learner writes (compile → link → objcopy)
└── updates.md              ← this file
```

Build gotchas noted for later:
- Must compile with **`-DSTM32F405xx`** or the register headers won't resolve.
- Startup calls `SystemInit()` (from `system_stm32f4xx.c`) and `__libc_init_array`
  (from the C library — link with `--specs=nano.specs --specs=nosys.specs`).

---

# Lessons so far

## Lesson 1 — The memory model (mental model of a bare-metal chip)

- **No OS = no butler.** On a PC the OS loads your program and places everything.
  On the bare F405, nothing does — *you* provide that setup (that's what the linker
  script + startup code are for).
- **The linker script is a floor plan of memory** — it says what goes where.
- **Two kinds of memory, fundamentally different:**
  - **FLASH = printed textbook** — permanent (survives power-off), read-only at
    runtime. Holds the **program + constants**. (1 MB @ `0x08000000`)
  - **RAM = whiteboard** — fast, read/write, but **wiped blank on power-off**.
    Holds **variables + the stack**. (128 KB @ `0x20000000`)
- **The one magic address:** at power-on the CPU mechanically reads the first 8 bytes
  at `0x08000000`: first 4 = **initial stack pointer**, next 4 = **address to start
  executing** (reset handler). This table is the **vector table** (`.isr_vector`), and
  it **must be placed first, at `0x08000000`**, or the chip boots into garbage.

## Lesson 2 — `.data` vs `.bss` (the two-homes puzzle)

The puzzle: `int speed = 100;` must *live* in RAM (it changes), but RAM is blank at
boot. So where does `100` come from?

- **`.data` = initialized variables** (e.g. `speed = 100`, `gain = 0.8`). Their values
  are **stored in flash** (the textbook) and **copied into RAM at boot** (transcribed
  onto the whiteboard). They have **two homes**: a flash storage copy + a live RAM copy.
- **`.bss` = zero-initialized variables** (e.g. `count;`, `buffer[256];`). Start at 0,
  so there's **nothing worth storing in flash** — startup just **blanks that RAM region
  to zero**. Costs zero flash.
- `.data` and `.bss` are **two separate groups of variables**, not a source/destination
  pair. Both live in RAM; the difference is only "was the initial value worth storing in
  flash?"

| Kind | Section | In flash? | In RAM? | Startup does |
|------|---------|-----------|---------|--------------|
| code + constants | `.text` | ✅ | — | nothing (runs from flash) |
| initialized vars | `.data` | stores values | ✅ | **copies** flash → RAM |
| zero-init vars | `.bss` | — | ✅ | **zeros** the region |

**Full boot story:** CPU reads SP + reset vector → reset handler copies `.data`
(flash→RAM) and zeros `.bss` → calls `SystemInit()` → calls `main`.

## Lesson 3 — Reading the startup file to find the "contract"

The startup `.s` and the linker script are two halves of a contract: the startup code
**uses** boundary addresses; the linker script must **define** them.

**Technique to find the contract:** find symbols that are **referenced but never
defined** in the startup file.

Four assembly idioms needed:
- `Name:` (colon) — **defines** a symbol *here* (internal; linker doesn't supply it).
- `ldr rX, =Name` — load the **address** of `Name` into rX. (How boundary symbols are
  referenced.)
- `.word Name` — place `Name`'s address as a literal (vector table, data pool).
- `bl Name` — call function `Name`.

**Procedure:** in `Reset_Handler`, list every `ldr rX, =something`; for each, search the
file for `something:`. Those *without* a colon definition are what the linker script owes.

**Reading assembly gotcha:** code does **not** run top-to-bottom — it jumps via labels.
The `.data`/`.bss` loops use the "jump to the test first, body sits above it" idiom, so
they don't *look* like loops when read straight down. You have to trace the branches.
The startup file even comments the two chores ("Copy the data segment…", "Zero fill the
bss segment.").

## The six contract symbols (what `linker.ld` must define)

Naming convention: `s` = start, `e` = end, `i` = init.

| Symbol | Reads as | Meaning | Lives in |
|--------|----------|---------|----------|
| `_sdata`  | start of data      | start of `.data` in RAM        | RAM |
| `_edata`  | end of data        | end of `.data` in RAM          | RAM |
| `_sidata` | start of init-data | **source** of `.data` values   | **FLASH** ⚠️ |
| `_sbss`   | start of bss       | start of `.bss` in RAM         | RAM |
| `_ebss`   | end of bss         | end of `.bss` in RAM           | RAM |
| `_estack` | end of stack       | **top of RAM**; SP starts here and grows *down* | RAM (top) |

Key nuances:
- **`_sidata` is the odd one out — it's a FLASH address** (the textbook copy of
  `.data`). It gets defined via the special "load address" (LMA) mechanism in the
  linker script. This is the trickiest line in the script.
- **`_estack` = the very top of RAM** (`0x20000000 + 128K`); the stack grows downward
  from there.

---

# Where we are now / next step

**Lesson 4 (in progress): writing `linker.ld`.** The script has two halves:
1. `MEMORY` — declare the physical regions (FLASH, RAM). ← learner is writing this now.
2. `SECTIONS` — place `.isr_vector`/`.text`/`.data`/`.bss` and **define the six
   contract symbols above**. (Harder half; `_sidata` via load-address is the crux.)

`MEMORY` block shape the learner is filling in:
```
MEMORY
{
  <NAME> (<permissions>) : ORIGIN = <address>, LENGTH = <size>
  ...
}
```
Permissions to reason about: `r` read, `w` write, `x` execute — flash vs RAM differ.

**Immediate next action:** learner writes the `MEMORY` block (real names, addresses,
lengths, reasoned permissions) → Claude checks it → then move on to `SECTIONS`.

---

# 2026-12-21 — Workspace standardized; build green; clock driver written

## Where we are
- Linker/Makefile/main/UART done and **build passes** (`make -C controller` →
  `firmware.elf` + `.bin`, FLASH ~5 KB, RAM ~432 B). Blinker/heartbeat removed;
  `main()` calls `clock_init()` then `uart1_init()`, prints the boot banner +
  `SYSCLK = 168000000 Hz`, idles. No board available — everything since the
  linker script is **build-verified only** (theoretical until hardware arrives).
- Drivers split into files per `AGENTS.md`: `uart.c`/`uart.h`, `clock.c`/`clock.h`.
  `_init()` stub added in `main.c` (crti.o skipped by `-nostartfiles`; newlib
  `__libc_init_array` needs it).
- Toolchain installed: official Arm GNU Toolchain 15.2.rel1 tarball in `~/opt`
  (Homebrew formula lacked newlib; cask needed sudo), binaries symlinked into
  `/opt/homebrew/bin`; `dfu-util` 0.11 via brew. Makefile adds `-DHSE_VALUE=8000000U`.

## Lessons added
- **Clock tree (T003):** reset default is HSI 16 MHz internal RC — the 8 MHz HSE
  crystal is NOT used until enabled. Path: HSE / PLLM=8 = 1 MHz → × PLLN=336 =
  336 MHz VCO → / PLLP=2 = 168 MHz SYSCLK; PLLQ=7 (48 MHz USB, unused). Order:
  enable HSE → wait HSERDY → flash 5 WS + caches → PLL config → PLLON wait PLLRDY →
  AHB /1, APB1 /4 (42 MHz), APB2 /2 (84 MHz) → SW=PLL wait SWS → SystemCoreClock.
  Gotcha: USART1 is on APB2, so BRR must use PCLK2 (84 MHz) — BRR = 84e6/115200 = 729
  (register = USARTDIV × 16, encoded mantissa 45 + fraction 9/16 → 115,226 Hz).
- **SPI1 + WHO_AM_I (T004) theory:** SPI is a 4-wire circular shift register (MOSI,
  MISO, SCK, CS). SPI1 on PA5/6/7 (AF5), CS PA4 as GPIO output high; master, mode 0,
  MSB first, 8-bit, software NSS (`SSM`/`SSI`), prescaler /128 → 656 kHz. Read =
  CS low, send `0x75 | 0x80`, clock dummy byte, CS high. WHO_AM_I (0x75) expected
  `0x47` proves the whole chain; 0x00/0xFF triage in `tests/README.md`. Still to
  verify in datasheet: whether ICM-42688-P needs a dummy byte before read data.

## Next
Write `spi.c`/`spi.h` + WHO_AM_I read (T004); when board arrives, run T001→T004 on
hardware. Detailed task briefs in `tasks/`, current state in `PROGRESS.md`.

---

# 2026-12-25 — T004 firmware: SPI1 driver + ICM-42688-P WHO_AM_I

## Where we are
- `spi.c`/`spi.h`: SPI1 master on PA5/6/7 (AF5), CS PA4 as software GPIO (driven high
  before switching to output so it never glitches low). Mode 0, MSB first, 8-bit,
  software NSS (`SSM`/`SSI`), BR /128 → 84 MHz / 128 ≈ 656 kHz.
  `spi1_transfer()` writes DR, waits RXNE, reads DR.
- `icm42688.c`/`icm42688.h`: `icm42688_who_am_i()` → CS low, send `0x75 | 0x80`,
  send dummy `0x00` and capture MISO, CS high. Expect `0x47`.
- `main.c` prints `ICM-42688-P WHO_AM_I = 0x.. (OK/unexpected)` after boot banner.
- Makefile `C_SOURCES` updated. Build passes: text 5368 B, data 96 B, bss 336 B.

## Lesson notes
- SPI is a circular shift register: address byte (`bit7=1` = read) goes out on MOSI
  while MISO is ignored; the slave shifts the register value out during the next
  8 clocks, which the dummy `0x00` supplies.
- Software CS: `BSRR` sets/clears PA4 without read-modify-write on ODR.
- Datasheet PDF in `documentation/` is image-only (no text layer), so the
  extra-dummy-byte question is settled experimentally on hardware: if WHO_AM_I
  reads shifted/`0x00`, revisit `icm42688_read_reg()`.

## Next
T005 — IMU wake/config + burst-read gyro/accel (firmware, no board needed).

---

# 2026-12-25 — T005: configure ICM-42688-P and read gyro/accel

## Where we are
- `delay.c`/`delay.h`: `delay_us`/`delay_ms` busy-wait on DWT->CYCCNT
  (enable TRCENA in DEMCR, then CYCCNTENA in DWT->CTRL).
- `icm42688.c`: `icm42688_init()` = soft reset `DEVICE_CONFIG (0x01) = 0x01` + 2 ms;
  `GYRO_CONFIG0 (0x4F) = 0x08` (±2000 dps, 100 Hz ODR); `ACCEL_CONFIG0 (0x50) = 0x28`
  (±8 g, 100 Hz ODR); `PWR_MGMT0 (0x4E) = 0x0F` (gyro LN 11, accel LN 11, temp on);
  wait 50 ms (45 ms gyro startup + 200 µs no-write rule).
- `icm42688_read_raw()`: 14-byte burst from `0x1D` (TEMP 2, ACCEL 6, GYRO 6, big-endian
  signed 16-bit). Conversion: gyro /16.4 → dps; accel /4096 → g; temp /132.48 + 25 → °C.
- `main.c`: who_am_i + init + print loop at 10 Hz; Makefile adds `delay.c` and
  `-u _printf_float`. Build passes: text 16492 B, data 460 B, bss 340 B (FLASH 16960 B).
- Datasheet confirmed from OCR'd PDF: SPI read = address byte (`R/W=1` + 7-bit addr)
  then data byte(s), no extra dummy byte — T004 framing was correct.

## Lesson notes
- Config registers can be written while sensors are OFF; power on last, then respect
  the startup settle time before trusting data.
- Register map summary (bank 0): `DEVICE_CONFIG 0x01`, `TEMP_DATA 0x1D-0x1E`,
  `ACCEL_XYZ 0x1F-0x24`, `GYRO_XYZ 0x25-0x2A`, `PWR_MGMT0 0x4E`, `GYRO_CONFIG0 0x4F`,
  `ACCEL_CONFIG0 0x50`, `WHO_AM_I 0x75`.
- ODR codes: 0x06=1 kHz, 0x07=200 Hz, 0x08=100 Hz, 0x09=50 Hz. FS codes: gyro
  0=±2000 dps … 3=±250; accel 0=±16 g, 1=±8 g, 2=±4 g, 3=±2 g.
- `printf("%f")` with newlib-nano needs `-u _printf_float` at link time.

## Next
T006 — I2C1 driver + DPS310 product ID (`0x0D` → `0x10`), then pressure/temp.

---

# 2026-12-25 — T006: I2C1 driver + DPS310 barometer

## Where we are
- `i2c1.c`/`i2c1.h`: I2C1 polling master on PB8 (SCL)/PB9 (SDA), AF4, open-drain,
  pull-up; APB1 clock enable; reset; `CR2.FREQ=42`, `CCR=210` (100 kHz Sm),
  `TRISE=43`; `ACK=1`, `PE=1` last. `i2c1_write()` / `i2c1_read()` return
  OK/NACK/TIMEOUT and implement the RM0090 1-, 2- and N-byte receive sequences
  (repeated START for register reads). F405 has no I2C_FLTR register.
- `dps310.c`/`dps310.h`: probe 0x77 then 0x76 for product ID 0x10; soft reset
  0x0C=0x09 + 40 ms; wait COEF_RDY+SENSOR_RDY; read 18 coefficient bytes in two
  9-byte bursts; `PRS_CFG=0x54`, `TMP_CFG=0x54|TMP_EXT`, `CFG_REG=0x0C`,
  `MEAS_CFG=0x07` (continuous P+T); read 6 raw bytes and compensate:
  Praw_sc=Praw/253952, Traw_sc=Traw/253952, pressure formula (Pa) /100 → hPa,
  temperature = c0*0.5 + c1*Traw_sc.
- `main.c`: initializes I2C1 + DPS310 after IMU and prints `BARO p=.. hPa t=.. C`
  in the 10 Hz loop.
- Build passes: text 18860 B, data 460 B, bss 380 B (FLASH 19328 B).
- **Verification marker:** register map/formula came from known values and were
  cross-checked against Betaflight `barometer_dps310.c`; the Infineon datasheet is
  still missing from `documentation/` — verify before trusting absolute readings.

## Lesson notes
- I2C vs SPI: shared 2-wire open-drain bus, address-based, START/STOP framing,
  ACK/NACK bit after every byte (no parity bit), master ACKs reads and NACKs the
  last byte.
- A "register read" is a write of the register address + repeated START + read.
- Every flag wait needs a timeout; `AF` (NACK) is cleared by writing 0.
- I2C1 is on APB1 (42 MHz), unlike SPI1/USART1 on APB2 (84 MHz).

## Next
T007 — combined telemetry loop (IMU + baro, steady 10–50 Hz).

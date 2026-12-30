# DECISIONS

Format: ID — date — decision — rationale — consequences.

## D001 — 2026-12-21 — Use C11, not C++
Rationale: bare-metal startup/linker/register code is natively C; matches Betaflight
reference code; avoids `.init_array`/heap requirements of C++ on a flight controller.
Consequences: write `extern "C"` guards in headers in case C++ is added later.

The purpose of the writing the flight controller rather than downloading betaflight is to demonstrate we know how to use bare metal C hence we must use C rather than C++

## D002 — 2026-12-21 — Bare-metal CMSIS, not CubeMX/HAL
Rationale: portfolio signal (hand-written code, no generated HAL), learning goal of
understanding the hardware from first principles. CubeMX would dilute authorship.
Consequences: we own startup/linker/peripheral init; use `stm32f405xx.h` register defs.

## D003 — 2026-12-21 — Standard linker script, CCM RAM excluded
Rationale: the six startup symbols and `.isr_vector` placement are the only hard
requirements; standard script is known-good boilerplate. CCM left out per learning log.
Consequences: FLASH 1024K @ `0x08000000`, RAM 128K @ `0x20000000`.

## D004 — 2026-12-21 — Telemetry = USART1 TX (PA9) 115200 8N1 + newlib printf
Rationale: no SWD/SWO (requires an STLink which we don't have) and USB CDC/BLE require much more stack (requires code to frame and sync and address data); a USB-TTL adapter on
pad T1 is the minimal "see the values" channel. Gives raw values with no interpretation
Consequences: `_write()` retarget in `main.c`; no RX needed for now.

## D005 — 2026-12-21 — standardized file-based workspace (STRUCTURE.md)
Rationale: persistent source of truth across agent sessions; on-demand context loading.
Consequences: root docs (`OBJECTIVE`, `PLAN`, `PROGRESS`, `DECISIONS`, `AGENTS`, `CLAUDE`),
`research/`, `specs/`, `tasks/`, `tests/`, `scripts/`, `outputs/`; PDFs stay in `documentation/`.

## D006 — 2026-12-21 — Sensors from Betaflight unified target
Rationale: SpeedyBee publishes no schematic; `SPEEDYBEEF405V4` target is authoritative.
Consequences: IMU ICM-42688-P on SPI1 (PA5/6/7, CS PA4, EXTI PC4); baro DPS310 on I2C1
(PB8/PB9); LED0 PC13; HSE 8 MHz; gyro align `CW90_DEG`.

## D007 — 2026-12-21 — Build with Makefile + arm-none-eabi-gcc
Rationale: simple, inspectable, reproducible; no vendor IDE required.
Consequences: flags include `-DSTM32F405xx`, `-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16
-mfloat-abi=hard`, `--specs=nano.specs --specs=nosys.specs -nostartfiles`.

## D008 — 2026-12-21 — Toolchain: official Arm GNU Toolchain 15.2.rel1 (tarball, no sudo)
Rationale: Homebrew `arm-none-eabi-gcc` formula ships no newlib (`stdio.h` missing);
Homebrew cask needs `sudo`. Official tarball extracted to
`~/opt/arm-gnu-toolchain-15.2.rel1-darwin-arm64-arm-none-eabi`, `bin/` symlinked into
`/opt/homebrew/bin`; `dfu-util` 0.11 via Homebrew.
Consequences: formula uninstalled; if reinstalled it will shadow the full toolchain on
PATH. Empty `_init()` stub added in `main.c` because `-nostartfiles` skips `crti.o` and
newlib's `__libc_init_array` references `_init`.

## D009 — 2026-12-21 — Clock driver: HSE 8 MHz → PLL → 168 MHz; UART BRR from PCLK2
Rationale: SYSCLK = 8 MHz / 8 × 336 / 2 = 168 MHz (VCO 336 MHz in 100–432 range);
flash 5 wait states required at 168 MHz / 3.3 V; HPRE /1, PPRE1 /4 (42 MHz max),
PPRE2 /2 (84 MHz max). USART1 is on APB2, so BRR is computed from PCLK2 (84 MHz),
not `SystemCoreClock` (168 MHz).
Consequences: `clock_init()` must run before `uart1_init()`; `-DHSE_VALUE=8000000U` in
Makefile overrides the ST header's 25 MHz default. Files: `clock.c`/`clock.h`,
`uart.c`/`uart.h` (driver split per D005 layout).

## D010 — 2026-12-25 — T005 IMU: gyro ±2000 dps, accel ±8 g, ODR 100 Hz
Rationale: ±2000 dps is the common multicopter gyro range (16.4 LSB/dps); ±8 g
(4096 LSB/g) gives 2× the resolution of ±16 g with headroom for bench/flight
accelerations; 100 Hz ODR matches the telemetry print rate. Init does a soft reset
(`DEVICE_CONFIG=0x01`, wait 2 ms), writes config while sensors are off, then sets
`PWR_MGMT0=0x0F` (gyro + accel low-noise) and waits 50 ms (datasheet: 45 ms gyro
startup, 200 µs no-write after OFF→ON). Burst-reads 14 bytes from `0x1D`
(temp + accel + gyro; task brief said 12 — temp adds 2). Data stays in sensor axes;
Betaflight `CW90_DEG` alignment is deferred to flight control.
Consequences: delays use DWT `CYCCNT` (`delay.c/h`, blocking busy-wait); `printf %f`
needs `-u _printf_float` (adds ~11 KB, still well under 1 MB flash).

## D011 — 2026-12-25 — T006 I2C1 polling driver; DPS310 from known values
Rationale: I2C1 is the only bus wired to the DPS310; polling with timeouts returns
NACK/TIMEOUT instead of hanging (T006 acceptance). Standard mode 100 kHz:
PCLK1 42 MHz → FREQ=42, CCR=210, TRISE=43. DPS310 datasheet is absent from
`documentation/`, so register map and compensation were written from known values
and cross-checked against Betaflight `barometer_dps310.c` (MPL-2.0), with a
"verify against datasheet" marker in `dps310.h/.c`. Probe order `0x77` then `0x76`
(target config doesn't state the address; Betaflight defaults to `0x76`).
Config: 32 Hz, 16x oversampling (`k=253952`), continuous pressure+temperature;
coefficients read in two 9-byte bursts (single 18-byte I2C read is unreliable).
Consequences: hardware + datasheet verification pending for T006; functional
on-board temperature is enabled (COEF_SRCE bit7 mirrored into TMP_CFG TMP_EXT).

## D012 - 2026-12-30 - Should we convert to a Zephyr RTOS based system or remain in C?
The purpose of this is to demonstrate bare metal capabilities, using an RTOS system would replace register writing with .dts setup defeating the purpose.  


# PROGRESS

**Updated:** 2026-12-25

## Current state
- Workspace standardized (`OBJECTIVE`, `PLAN`, `DECISIONS`, `AGENTS`, `CLAUDE`,
  `research/`, `specs/`, `tasks/`, `tests/`, `scripts/`, `outputs/`).
- `controller/linker.ld` — standard STM32F405RGT6 linker script written.
- `controller/Makefile` — build + `make flash` (dfu-util) written.
- `controller/main.c` — `clock_init()` → `uart1_init()` → boot banner + `SYSCLK`
  (168 MHz) → `spi1_init()` + WHO_AM_I print → `icm42688_init()` → `i2c1_init()` +
  `dps310_init()` (prints product ID/address or failure) → 10 Hz loop printing IMU
  (gyro/accel/temp) and BARO (pressure/temp) lines. `_init` stub added for newlib
  `__libc_init_array`.
- `controller/uart.c` / `uart.h` — USART1 TX (PA9) 115200 driver, printf retarget;
  BRR computed from PCLK2 (reads APB2 prescaler from `RCC->CFGR`).
- `controller/clock.c` / `clock.h` — `clock_init()`: HSE 8 MHz → PLL (M=8, N=336, P=2,
  Q=7) → 168 MHz; flash 5 WS + caches; AHB /1, APB1 /4 (42 MHz), APB2 /2 (84 MHz);
  switches SYSCLK to PLL and sets `SystemCoreClock = 168000000`. Makefile defines
  `-DHSE_VALUE=8000000U`.
- `documentation/` — STM32F405 datasheet, RM0090, ICM-42688-P datasheet (image-only,
  OCR'd for register checks), SpeedyBee manual, Betaflight unified target `config.h`.
  **DPS310 datasheet not yet downloaded** (see T006 verification note).
- `controller/spi.c` / `spi.h` — SPI1 master driver: PA5/6/7 AF5, CS PA4 software
  GPIO (high before output mode), mode 0, 8-bit, MSB first, software NSS, /128
  (≈656 kHz); `spi1_transfer()` polled one-byte exchange.
- `controller/delay.c` / `delay.h` — busy-wait `delay_us`/`delay_ms` using DWT
  `CYCCNT` (TRCENA + CYCCNTENA); used for sensor init timings and the print loop.
- `controller/icm42688.c` / `icm42688.h` — `icm42688_who_am_i()` reads reg `0x75`
  with read flag `0x80` + dummy `0x00`; full T005 driver: soft reset
  (`DEVICE_CONFIG=0x01`, wait 2 ms), `GYRO_CONFIG0` gyro ±2000 dps @ 100 Hz,
  `ACCEL_CONFIG0` accel ±8 g @ 100 Hz, `PWR_MGMT0=0x0F` (gyro+accel LN), wait 50 ms,
  14-byte burst read from `0x1D` (temp + accel + gyro), raw→unit conversion helpers.
  `main()` prints gyro/accel/temp at ~10 Hz. Makefile links `-u _printf_float`.
- `controller/i2c1.c` / `i2c1.h` — I2C1 polling master driver: PB8/PB9 AF4
  open-drain + pull-up, clocks GPIOB + I2C1 (APB1), reset, FREQ=42, CCR=210
  (100 kHz standard mode), TRISE=43, ACK+PE; `i2c1_write()` and `i2c1_read()`
  (register write + repeated START; 1/2/N-byte receive sequences per RM0090)
  return `i2c1_status_t` (OK / NACK / TIMEOUT) with timeouts on every flag wait.
  Called from `main.c` via `dps310.c`. Note: F405 has no `I2C_FLTR` register
  (F42/F43 only).
- `controller/dps310.c` / `dps310.h` — DPS310 baro driver: probes `0x77` then
  `0x76` for product ID `0x10`, soft reset (`0x0C=0x09`, 40 ms), waits
  COEF_RDY+SENSOR_RDY, reads 18 calibration bytes in two 9-byte bursts, configures
  32 Hz / 16x oversampling (`PRS_CFG=0x54`, `TMP_CFG=0x54|TMP_EXT`,
  `CFG_REG=0x0C`, `MEAS_CFG=0x07` continuous P+T), burst-reads 6 raw bytes and
  applies the datasheet compensation formula (Pa→hPa, °C). **Register map/formula
  taken from known values, cross-checked against Betaflight `barometer_dps310.c`;
  INFINEON DATASHEET STILL MISSING — verify before trusting absolute values.**
- `main.c` probes DPS310 after IMU init and prints `BARO p=.. hPa t=.. C` at ~10 Hz.
- Research facts extracted in `research/README.md`; hardware map in `specs/hardware.md`.
- Toolchain: official Arm GNU Toolchain 15.2.rel1 extracted to
  `~/opt/arm-gnu-toolchain-15.2.rel1-darwin-arm64-arm-none-eabi`, binaries symlinked
  into `/opt/homebrew/bin`; `dfu-util` 0.11 via Homebrew. (Homebrew `arm-none-eabi-gcc`
  formula lacks newlib — uninstalled.)

## Verified
- **Build passes** (`make -C controller`): firmware.elf/.bin produced, text 18860 B,
  data 460 B, bss 380 B (FLASH 19328 B, RAM 840 B). Only benign nosys link warnings
  (`_close`, `_fstat`, etc.).
- No board available: DFU flash, UART output, and 168 MHz clock behavior not yet
  verified on hardware (build-only verification so far).

## Next action
1. T007 firmware (theory/build): combined telemetry loop at a steady 10–50 Hz
   (IMU + baro; consider SysTick timing instead of `delay_ms`), tidy format per
   `specs/telemetry.md`. No board needed to write/compile.
2. When board available: flash (T001), verify UART (T002), verify clock (T003), then
   run T004–T006 on hardware (WHO_AM_I `0x47`; accel ≈ 1 g on one axis flat; gyro
   responds when rotated; DPS310 ID `0x10`, pressure ≈ 950–1030 hPa).
3. Add the Infineon DPS310 datasheet to `documentation/` and verify register map
   and compensation formula (currently from known values + Betaflight cross-check).

## Task status
- T001 Toolchain + build + flash — toolchain installed, build passes; flash pending board
- T002 Verify UART telemetry — pending (needs board + USB-TTL)
- T003 Clock 168 MHz — code written (`clock.c`: HSE→PLL 168 MHz, APB1 42/APB2 84;
  UART BRR from PCLK2; `-DHSE_VALUE=8000000U`); build passes, hardware verify pending
- T004 SPI1 + WHO_AM_I — firmware written (`spi.c/h`, `icm42688.c/h`, `main.c`);
  build passes; hardware verify pending
- T005 IMU configure + read — firmware written (`icm42688` init/read, `delay.c/h`,
  periodic print in `main.c`); build passes; hardware verify pending
- T006 I2C1 + DPS310 — firmware written (`i2c1.c/h`, `dps310.c/h`, `main.c`);
  build passes; hardware verify pending; datasheet verification pending
- T007 Combined telemetry loop — **next**

# OBJECTIVE

## Underlying objective
Build a from-scratch, bare-metal flight controller firmware for the **SpeedyBee F405 V4**
board (STM32F405RGT6), starting with a **sensor telemetry readout** milestone:
read the 6-axis IMU (gyroscope + accelerometer, ICM-42688-P) and barometer
(DPS310) and print live values over a serial link. Longer term, grow this into
a custom flight controller.

## Functional requirements
1. Firmware in **C11** using CMSIS register headers (no HAL/CubeMX runtime).
2. Boot from `0x08000000` via the ST startup file and our linker script into `main()`.
3. Human-readable telemetry output over **USART1 TX (PA9, 115200 8N1)** with `printf` retarget.
4. Read **ICM-42688-P** over **SPI1** (SCK PA5, MISO PA6, MOSI PA7, CS PA4) — verify with WHO_AM_I.
5. Read **DPS310** barometer over **I2C1** (SCL PB8, SDA PB9).
6. Continuously print gyro, accel, and baro values in a simple text format.
7. Flash via **USB DFU** (`dfu-util`), no SWD debugger required.

## Constraints and non-goals
- **Constraints:** no ST-Link/SWD; no SWO; single UART wire to a USB-TTL adapter for visibility;
  board has an 8 MHz HSE crystal; HSI (16 MHz) is the reset-default clock.
- **Non-goals for now:** motor/ESC control, PID/flight loop, Betaflight compatibility,
  USB-CDC or BLE telemetry, RTOS, dynamic memory allocation, CCM RAM usage,
  barometer/compass fusion, CubeMX/HAL code generation.

## Explicit assumptions
- The board is the V4 (ICM-42688-P + DPS310); V3 used BMI270 + SPL06.
- Pin assignments come from the Betaflight unified target `SPEEDYBEEF405V4` (`documentation/speedybee_f405_v4/betaflight_target/config.h`).
- A USB-TTL serial adapter is (or will be) connected to the **T1** pad (`PA9`) and GND.
- VDD/IO is 3.3 V; sensors sit on the board's internal 3.3 V rail.
- Stock Betaflight will be overwritten by flashing; recoverable via Betaflight Configurator.

## Research questions
- ICM-42688-P: exact SPI read/write framing, reset/wake sequence (`PWR_MGMT0`),
  full-scale config registers, burst-read layout, axis sign/rotation (`CW90_DEG` in Betaflight).
- DPS310: I2C address, product-ID register, measurement config, compensation formula.
- STM32F405: clock tree setup for 168 MHz from 8 MHz HSE; SPI1/I2C1/USART1 AF and baud settings.
- UART1 pads: confirm TX pad availability and 3.3 V logic levels in the SpeedyBee manual.

## Architectural decisions to make (tracked in DECISIONS.md)
- Build toolchain and flags (Makefile + arm-none-eabi-gcc) — **decided**.
- Clock strategy: stay on HSI 16 MHz for bring-up, then PLL to 168 MHz — **decided**.
- Driver/file layout under `controller/` as sensors are added — open.
- Telemetry text format — open (see `specs/telemetry.md`).

## Measurable success criteria
- `make` produces `controller/build/firmware.elf` and `.bin` without warnings.
- Flashing via DFU yields `SpeedyBee F405 V4 bare-metal boot OK` and heartbeats at 115200.
- IMU WHO_AM_I reads `0x47`; gyro/accel readings change appropriately when the board moves.
- Baro product ID reads `0x10`; pressure ≈ local atmospheric pressure (~1010 hPa) and temperature sane.
- Combined loop prints all values at a steady 10–50 Hz.

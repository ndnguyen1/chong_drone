# Hardware specification — SpeedyBee F405 V4

Source of truth: `documentation/speedybee_f405_v4/betaflight_target/config.h`
and `research/README.md`.

## Memory map
| Region | Origin | Size | Permissions |
|---|---|---|---|
| FLASH | `0x08000000` | 1024K | rx |
| RAM | `0x20000000` | 128K | xrw |
| CCM RAM | `0x10000000` | 64K | (unused for now) |

Vector table at `0x08000000`; `_estack = 0x20020000`.

## Peripheral allocation (firmware view)
| Peripheral | Pins | Device | Status |
|---|---|---|---|
| USART1 (TX only) | TX `PA9` (AF7), pad T1 | USB-TTL adapter | driver written (`uart.c`); T002 pending |
| SPI1 | SCK `PA5`, MISO `PA6`, MOSI `PA7`, CS `PA4` (manual GPIO), EXTI `PC4` | ICM-42688-P | next (T004/T005) |
| I2C1 | SCL `PB8`, SDA `PB9` (open-drain, pull-ups) | DPS310 baro | planned (T006) |
| GPIO | `PC13` | status LED0 | unused (blinker removed) |

Pin AF numbers to confirm in RM0090 datasheet tables:
USART1 TX on PA9 = AF7; SPI1 on PA5/6/7 = AF5; I2C1 on PB8/PB9 = AF4.

## Clock
- Reset default: HSI 16 MHz, `SystemCoreClock = 16000000`.
- Board HSE: 8 MHz crystal (`SYSTEM_HSE_MHZ 8`); `-DHSE_VALUE=8000000U` in Makefile
  overrides ST's 25 MHz default.
- Implemented in `clock.c` (T003, build-verified): SYSCLK 168 MHz (HSE 8 MHz / M=8 ×
  N=336 / P=2, Q=7), AHB 168 MHz, APB1 42 MHz (/4), APB2 84 MHz (/2); flash 5 WS.

## SPI1 settings for ICM-42688-P (initial)
- Master, mode 0 (CPOL=0, CPHA=0) or mode 3, MSB first, 8-bit, software NSS.
- Start at ≤ 1 MHz (BR divisor), raise after first light; chip max 24 MHz.
- Read: first byte `reg | 0x80`; write: `reg & 0x7F`; CS low for full transfer.

## I2C1 settings for DPS310 (initial)
- Standard mode 100 kHz, 7-bit address `0x77`.
- Verify product ID via register `0x0D` (expect `0x10`) before configuring.

## Safety
- Props removed / ESCs unpowered during all sensor work.
- No motor pin configuration in this milestone.

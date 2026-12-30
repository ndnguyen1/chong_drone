# Tests & verification

No host-side unit tests yet; verification is build checks plus bench procedures.
Each task in `tasks/` names its verification method; this file holds the shared protocol.

## Build check (host)
```
make -C controller clean
make -C controller
```
Pass: zero errors; `arm-none-eabi-size` output shows text+data < 1024K flash,
data+bss < 128K RAM; `controller/build/firmware.bin` exists.

## Flash check (host + board)
1. Board plugged in while holding BOOT.
2. `dfu-util -l` lists `[0483:df11]` with `Internal Flash /0x08000000`.
3. `make -C controller flash` reports download complete and device reset.

## Serial check (board + USB-TTL)
Wiring: adapter RX ← pad **T1** (`PA9`); adapter GND ↔ board GND; do not connect adapter
TX/VCC unless needed. Terminal at 115200 8N1. Expected at each milestone:

| Milestone | Expected observation |
|---|---|
| T001/T002 | boot banner + `SYSCLK = 168000000 Hz` (current code runs `clock_init()` first; 16 MHz only if clock init is skipped) |
| T003 | `SYSCLK = 168000000 Hz`, UART still legible at 115200 |
| T004 | `ICM42688 WHO_AM_I = 0x47` |
| T005 | accel ≈ (0,0,1) g when flat; rotating board spikes gyro on matching axis |
| T006 | product ID `0x10`; pressure ≈ ambient (~950–1030 hPa); temperature sane |
| T007 | combined lines at steady rate, no resets or garbled bytes |

## Failure triage
- Nothing on serial: check TX pad (T1), GND, baud 115200, PA9 AF7 config, `USART1->BRR`.
- Garbled text: clock/BRR mismatch (ensure `SystemCoreClock` matches actual clock and
  UART BRR uses PCLK2 = APB2 prescaler output).
- WHO_AM_I `0x00`/`0xFF`: check CS (PA4) toggling, MISO/MOSI/SCK pins, SPI mode/divider.

# PLAN

Goal: telemetry from gyro + accelerometer + barometer printed over UART, then onward to a
custom flight controller. Each phase is verifiable on hardware; do not start a phase
until the previous one's acceptance criteria pass.

## Execution graph
```
T001 build+flash (needs toolchain)
  └─> T002 verify UART telemetry channel
        ├─> T003 clock PLL 168 MHz (optional before sensors; recommended)
        ├─> T004 SPI1 bring-up + ICM-42688-P WHO_AM_I
        │     └─> T005 configure + read gyro/accel
        └─> T006 I2C1 bring-up + DPS310 baro
              └─> T007 combined telemetry loop  <-- milestone: sensor readout
```
T004–T005 and T006 are independent after T002/T003 and could be split across sessions
or subagents, but default to sequential single-agent work; hardware benches are shared.

## Phases
1. **P0 — Toolchain & first boot** (T001, T002): build, DFU flash, UART output verified.
2. **P1 — Clock** (T003): HSE 8 MHz → PLL → 168 MHz; `HSE_VALUE` = 8 MHz.
3. **P2 — IMU** (T004, T005): SPI1 plumbing, WHO_AM_I = 0x47, wake/config, burst-read 6-axis.
4. **P3 — Barometer** (T006): I2C1 plumbing, DPS310 product ID 0x10, pressure/temp readout.
5. **P4 — Integrated telemetry** (T007): steady 10–50 Hz text stream of all values.
6. **P5 — Future / out of scope for now**: control loop, motor PWM/DShot, receiver, attitude
   estimation, Betaflight-compatible config. Re-plan when P4 is done.

## Priorities
- Correctness and verifiability over speed; hardware-blocking unknowns first
  (toolchain, serial adapter availability).
- Keep every step observable: if a task can't print or blink its result, it isn't done.

## Known blockers / open questions
- `arm-none-eabi-gcc` and `dfu-util` are not installed on the dev Mac (T001).
- USB-TTL adapter wiring to pad T1 and voltage check (T002).
- Verify DPS310 I2C pull-ups on the board and whether it shares I2C1 with anything else
  (Betaflight `MAG_I2C_INSTANCE`/`BARO_I2C_INSTANCE` = I2C1; compass pads also on PB8/PB9).

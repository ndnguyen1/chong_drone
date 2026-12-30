# Telemetry specification (draft)

Physical layer: USART1 TX `PA9` → USB-TTL RX, **115200 8N1, 3.3 V**, newline `\n`
(formatted with `\r\n` by `uart1_puts`, `printf` emits `\n` only — viewer should accept both).

## Current (bring-up, T001–T006)
```
SpeedyBee F405 V4 bare-metal boot OK
SYSCLK = 168000000 Hz
ICM-42688-P WHO_AM_I = 0x47 (OK)
ICM-42688-P configured: gyro +/-2000 dps, accel +/-8 g, ODR 100 Hz
DPS310 product ID = 0x10 at I2C addr 0x77
IMU gx=    0.12 gy=   -0.05 gz=    0.30 dps  ax=  0.001 ay= -0.002 az=  0.998 g  t=25.0 C
BARO p=1013.25 hPa  t=24.50 C
```
(Loop prints at ~10 Hz. No heartbeat/LED output — blinker removed. Hardware and
DPS310-datasheet verification pending.)

## Target format (T007, draft — refine when implementing)
One line per sample set, human-readable text:
```
IMU  gx=   0.12 gy=  -0.05 gz=   0.30 dps   ax=  0.01 ay= -0.02 az=  0.98 g
BARO p=1013.2 hPa  t=24.5 C
```
- Rates: 10–50 Hz total; baro may be slower (its conversion takes ~10–40 ms) and can be
  printed every Nth loop.
- Units: gyro in °/s, accel in g, pressure in hPa, temperature in °C.
- Keep raw counts available behind a debug flag if conversions look wrong.
- Text was chosen over binary for zero-tool parsing and easy eyeballing; can move to CSV
  or binary later if data logging requires it.

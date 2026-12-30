# T005 — Configure ICM-42688-P and read gyro + accelerometer

**Objective:** wake/configure the 6-axis IMU and output live gyro and accel values.

**Inputs:** T004 SPI1 driver, ICM-42688-P datasheet (`PWR_MGMT0`, `GYRO_CONFIG0`,
`ACCEL_CONFIG0`, burst read starting `0x1D`, full-scale/sensitivity tables),
`specs/telemetry.md`.

**Dependencies:** T004 (and T003 preferred).

**Deliverables:** `icm42688` driver with init, burst read of 12 data bytes (temp +
accel + gyro registers), raw-to-unit conversion, periodic print.

**Acceptance criteria:**
- Device exits reset/wake correctly; gyro + accel enabled in low-noise mode.
- Chosen full-scale ranges documented (e.g. gyro ±2000 dps, accel ±16 g or lower).
- Flat and still: accel ≈ 1 g on one axis, others near 0; gyro near 0 with small noise.
- Rotating board: gyro responds on the expected axis with correct sign; values in °/s.
- Signed 16-bit big-endian values decoded correctly.

**Scope boundaries:** IMU only; no baro, no fusion, no FIFO/interrupt-driven capture yet.

**Verification:** serial check row T005; compare axis orientation with `CW90_DEG` note in research.

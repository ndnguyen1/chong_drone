# T007 — Integrated sensor telemetry loop

**Objective:** combine IMU and baro readouts into one steady, readable telemetry stream.

**Inputs:** T005 IMU driver, T006 baro driver, `specs/telemetry.md`,
`controller/main.c`.

**Dependencies:** T005 and T006.

**Deliverables:** main loop polling IMU and baro, formatting per `specs/telemetry.md`
(or refined format recorded in DECISIONS.md), updated `updates.md` milestone log.

**Acceptance criteria:**
- Lines print steadily at 10–50 Hz (baro may print at lower rate/divider).
- No dropped/corrupted bytes; no sensor faults after several minutes of running.
- Values match behavior seen in T005/T006; moving board changes IMU; pressure sane.
- CPU loop timing simple and documented (SysTick/timer delay or busy-wait).

**Scope boundaries:** readout milestone only; no control loop, motors, receiver, or logging format beyond text.

**Verification:** serial check row T007; save a capture to `outputs/captures/`.

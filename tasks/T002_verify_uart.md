# T002 — Verify UART1 telemetry channel

**Objective:** confirm `printf`/`uart1_puts` output reaches a host terminal over USART1.

**Inputs:** T001 flashed firmware; USB-TTL adapter; `controller/main.c`;
`specs/hardware.md`; `specs/telemetry.md`.

**Dependencies:** T001.

**Deliverables:** observation of boot banner, `SYSCLK = 16000000 Hz`, heartbeats at
115200; a captured log optionally saved to `outputs/captures/`.

**Acceptance criteria:**
- Text appears legibly at 115200 8N1 (no garbling).
- `heartbeat N` increments at roughly 1 Hz; PC13 LED toggles visibly.
- Wiring documented (adapter RX ← T1/PA9, GND common, 3.3 V logic).

**Scope boundaries:** TX only; no RX interrupt, no binary protocol, no clock changes.

**Verification:** `tests/README.md` serial check row T001/T002.

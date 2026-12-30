# T004 — SPI1 bring-up and ICM-42688-P WHO_AM_I

**Objective:** prove the SPI1 chain by reading the IMU identity register.

**Inputs:** `specs/hardware.md` (SPI1: PA5/PA6/PA7, CS PA4), `research/README.md`,
ICM-42688-P datasheet (register map section, SPI interface), RM0090 SPI chapter.

**Dependencies:** T002 (and T003 preferred for clock clarity).

**Deliverables:** SPI1 + CS GPIO init, `spi_transfer()` helper, and a `WHO_AM_I`
read printed over UART (reg `0x75`, expect `0x47`).

**Acceptance criteria:**
- SPI1 master mode 0 (or 3), MSB-first, 8-bit, software NSS, conservative clock (≤ 1 MHz).
- CS (PA4) held low for whole transaction, high otherwise; first byte `0x75 | 0x80`.
- Printed WHO_AM_I == `0x47` consistently across resets.
- SPI registers/pins match `specs/hardware.md` and Betaflight config.

**Scope boundaries:** identity read only; no sensor configuration or data reads; no DMA/interrupts yet.

**Verification:** serial check row T004; if `0x00`/`0xFF`, follow `tests/README.md` triage.

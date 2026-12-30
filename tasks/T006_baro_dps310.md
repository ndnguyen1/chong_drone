# T006 — I2C1 bring-up and DPS310 barometer readout

**Objective:** talk to the barometer over I2C1 and output pressure and temperature.

**Inputs:** `specs/hardware.md` (I2C1: SCL PB8, SDA PB9), DPS310 datasheet (product ID
`0x0D`, config/measurement registers, raw data + compensation), RM0090 I2C chapter.

**Dependencies:** T002 (and T003 preferred).

**Deliverables:** I2C1 init + read/write helper, DPS310 driver, printed product ID and
pressure/temperature values.

**Acceptance criteria:**
- I2C1 100 kHz, 7-bit address `0x77` (probe if no ACK), open-drain pins with pull-ups.
- Product ID reads `0x10`.
- Pressure ≈ local atmospheric (~950–1030 hPa) and changes slightly with altitude/hand;
  temperature plausible; conversion uses datasheet compensation (or at least documented raw).
- Bus recovers/returns error instead of hanging if sensor absent.

**Scope boundaries:** baro only; no compass, no altitude fusion.

**Verification:** serial check row T006.

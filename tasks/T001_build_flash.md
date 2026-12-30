# T001 — Install toolchain, build, and flash first boot

**Objective:** get the current `controller/` sources compiling and running on the board.

**Inputs:** `controller/linker.ld`, `controller/Makefile`, `controller/main.c`,
`controller/startup_stm32f405xx.s`, `controller/system_stm32f4xx.c`, `controller/CMSIS/Include/`.

**Dependencies:** none.

**Deliverables:** installed `arm-none-eabi-gcc` and `dfu-util`; clean
`controller/build/firmware.elf` and `.bin`.

**Acceptance criteria:**
- `make -C controller` succeeds with no errors (ideally no warnings).
- Size report fits flash/RAM.
- `dfu-util -l` sees the board in DFU; `make -C controller flash` succeeds.

**Scope boundaries:** do not add SPI/I2C/clock code; do not touch motor pins.

**Verification:** `tests/README.md` build and flash checks; board boots and prints banner
over UART (full check in T002).

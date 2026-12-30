# T003 — Configure PLL to 168 MHz from 8 MHz HSE

**Objective:** switch SYSCLK from HSI 16 MHz to HSE-based PLL 168 MHz so later timing
(SPI/I2C/baud) matches spec and is documented.

**Inputs:** `controller/system_stm32f4xx.c`, `controller/CMSIS/Include/system_stm32f4xx.h`,
`controller/CMSIS/Include/stm32f405xx.h`, RM0090 RCC chapter, `specs/hardware.md`
(HSE = 8 MHz).

**Dependencies:** T002 (need visible output to verify).

**Deliverables:** clock init code (PLL config, flash wait states, APB prescalers,
`SystemCoreClock` update) and corrected `HSE_VALUE` (8 MHz).

**Acceptance criteria:**
- `SYSCLK = 168000000 Hz` printed, UART still legible at 115200.
- `SystemCoreClock` reflects the real clock; `SystemCoreClockUpdate()` agrees.
- No HardFaults during flash wait-state transition.

**Scope boundaries:** keep current UART/setup behavior; don't add sensor code yet.

**Verification:** serial check row T003 in `tests/README.md`; optionally measure with timer.

#ifndef DELAY_H
#define DELAY_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Busy-wait delays using the Cortex-M4 DWT cycle counter (CPU cycles at
 * SystemCoreClock). Blocking; fine for bring-up and sensor init timings.
 */
void delay_us(uint32_t us);
void delay_ms(uint32_t ms);

#ifdef __cplusplus
}
#endif

#endif /* DELAY_H */

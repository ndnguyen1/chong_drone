#ifndef CLOCK_H
#define CLOCK_H

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Clock driver — HSE 8 MHz -> PLL -> SYSCLK 168 MHz (T003).
 *
 * Target: SYSCLK = HCLK = 168 MHz, APB1 = 42 MHz, APB2 = 84 MHz.
 * Call before any peripheral init whose timing depends on the clock
 * (e.g. uart1_init()) so SystemCoreClock is already 168 MHz.
 */
void clock_init(void);

#ifdef __cplusplus
}
#endif

#endif /* CLOCK_H */

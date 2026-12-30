/*
 * DWT cycle-counter busy-wait delays.
 *
 * DWT->CYCCNT increments once per CPU clock. To use it we must first set
 * TRCENA (DEMCR bit 24) to power up the debug/trace block, then set CYCCNTENA
 * in DWT->CTRL to start the counter.
 */

#include "stm32f4xx.h"
#include "delay.h"

static void dwt_init(void)
{
    static int ready = 0;
    if (!ready) {
        CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
        DWT->CYCCNT = 0;
        DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
        ready = 1;
    }
}

void delay_us(uint32_t us)
{
    dwt_init();
    uint32_t start = DWT->CYCCNT;
    uint32_t cycles = us * (SystemCoreClock / 1000000U);
    /* unsigned subtraction handles CYCCNT wrap-around */
    while ((DWT->CYCCNT - start) < cycles) {
    }
}

void delay_ms(uint32_t ms)
{
    delay_us(ms * 1000U);
}

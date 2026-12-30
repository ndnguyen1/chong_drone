/*
 * Clock driver — HSE 8 MHz -> PLL -> SYSCLK 168 MHz (T003).
 *
 * Clock tree math:
 *   HSE 8 MHz / PLLM(8)  =   1 MHz  PLL input (must be 1-2 MHz)
 *   VCO   1 MHz x PLLN(336) = 336 MHz  (must be 100-432 MHz)
 *   SYSCLK = VCO / PLLP(2)  = 168 MHz
 *   PLLQ   = VCO / 7        =  48 MHz  (USB/SDIO; unused for now)
 *   HCLK   = SYSCLK / 1     = 168 MHz  (CPU, AHB)
 *   APB1   = HCLK / 4       =  42 MHz  (max 42 MHz)
 *   APB2   = HCLK / 2       =  84 MHz  (max 84 MHz; USART1, SPI1 live here)
 */

#include "stm32f4xx.h"
#include "clock.h"

#define PLL_M 8U
#define PLL_N 336U
#define PLL_P 2U
#define PLL_Q 7U

void clock_init(void)
{
    /* 1. Enable HSE and wait for the crystal oscillator to stabilize.
     *    HSERDY stays 0 for a few ms while the crystal starts ringing. */
    RCC->CR |= RCC_CR_HSEON;
    while (!(RCC->CR & RCC_CR_HSERDY)) {
    }

    /* 2. Flash: 5 wait states at 168 MHz / 3.3 V (2.7-3.6 V range), plus
     *    prefetch and instruction/data caches. Must be set BEFORE raising
     *    SYSCLK, or the next flash fetch returns garbage while the CPU
     *    waits for a single flash access time. */
    FLASH->ACR = FLASH_ACR_LATENCY_5WS
               | FLASH_ACR_PRFTEN
               | FLASH_ACR_ICEN
               | FLASH_ACR_DCEN;

    /* 3. Program the PLL: M/N/Q fields, PLLP encoded as /2 (field 00),
     *    and select HSE as the PLL source. PLLCFGR layout:
     *    PLLM [5:0], PLLN [14:6], PLLP [17:16], PLLSRC [22], PLLQ [27:24]. */
    RCC->PLLCFGR = (PLL_M << RCC_PLLCFGR_PLLM_Pos)
                 | (PLL_N << RCC_PLLCFGR_PLLN_Pos)
                 | ((PLL_P / 2U - 1U) << RCC_PLLCFGR_PLLP_Pos)
                 | RCC_PLLCFGR_PLLSRC_HSE
                 | (PLL_Q << RCC_PLLCFGR_PLLQ_Pos);

    /* 4. Enable the PLL and wait until it reports locked. */
    RCC->CR |= RCC_CR_PLLON;
    while (!(RCC->CR & RCC_CR_PLLRDY)) {
    }

    /* 5. Bus prescalers: AHB /1, APB1 /4 (42 MHz), APB2 /2 (84 MHz).
     *    Set BEFORE switching SYSCLK to PLL so the peripheral buses never
     *    see an over-limit clock, even briefly. */
    RCC->CFGR = (RCC->CFGR & ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2))
              | RCC_CFGR_HPRE_DIV1
              | RCC_CFGR_PPRE1_DIV4
              | RCC_CFGR_PPRE2_DIV2;

    /* 6. Switch the SYSCLK mux from HSI to PLL, then wait until SWS
     *    (status) confirms the switch actually happened. */
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) {
    }

    /* 7. Update the software clock variable so timing math (and the
     *    printf banner) reflects the real 168 MHz SYSCLK. */
    SystemCoreClock = 168000000U;
}

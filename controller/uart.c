/*
 * USART1 driver — TX-only telemetry on PA9 (AF7), header pad "T1".
 * 115200 8N1, newlib printf retarget via _write().
 */

#include <stdio.h>
#include "stm32f4xx.h"
#include "uart.h"

#define UART_BAUD 115200U

/* USART1 is clocked from APB2 (PCLK2 = SYSCLK divided by the PPRE2 prescaler).
 * PPRE2 encoding: 0xx = /1, 100 = /2, 101 = /4, 110 = /8, 111 = /16. */
static uint32_t usart1_clock_hz(void)
{
    static const uint8_t shift[8] = {0, 0, 0, 0, 1, 2, 3, 4};
    uint32_t ppre2 = (RCC->CFGR & RCC_CFGR_PPRE2) >> RCC_CFGR_PPRE2_Pos;
    return SystemCoreClock >> shift[ppre2];
}

void uart1_init(void)
{
    /* Enable GPIOA and USART1 clocks */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN;

    /* PA9 -> alternate function 7 (USART1_TX) */
    GPIOA->MODER &= ~(3U << (9 * 2));
    GPIOA->MODER |=  (2U << (9 * 2));
    GPIOA->OSPEEDR |= (3U << (9 * 2));
    GPIOA->AFR[1] &= ~(0xFU << ((9 - 8) * 4));
    GPIOA->AFR[1] |=  (7U << ((9 - 8) * 4));

    USART1->CR1 = 0;
    USART1->CR2 = 0;
    USART1->CR3 = 0;
    /* OVER8 = 0: BRR = fck / baud = USARTDIV * 16 (fck = PCLK2) */
    uint32_t pclk2 = usart1_clock_hz();
    USART1->BRR = (pclk2 + UART_BAUD / 2U) / UART_BAUD;
    USART1->CR1 |= USART_CR1_UE | USART_CR1_TE;
}

void uart1_putc(char c)
{
    while (!(USART1->SR & USART_SR_TXE)) {
    }
    USART1->DR = (uint8_t)c;
}

void uart1_puts(const char *s)
{
    while (*s) {
        if (*s == '\n') {
            uart1_putc('\r');
        }
        uart1_putc(*s++);
    }
}

/* newlib retarget so printf() goes out of USART1 */
int _write(int fd, char *ptr, int len)
{
    (void)fd;
    for (int i = 0; i < len; i++) {
        uart1_putc(ptr[i]);
    }
    return len;
}

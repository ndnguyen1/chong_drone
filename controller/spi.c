/*
 * SPI1 master driver (T004).
 *
 * SPI1 pins are on GPIOA, AF5:
 *   PA5 = SCK, PA6 = MISO, PA7 = MOSI
 * CS is PA4 as a plain GPIO output ("software NSS"): we control exactly when
 * the transaction starts and ends, and the slave ends it on CS rising edge.
 */

#include "stm32f4xx.h"
#include "spi.h"

#define SPI1_CS_PIN 4U

void spi1_init(void)
{
    /* Enable GPIOA and SPI1 clocks (SPI1 is on APB2) */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB2ENR |= RCC_APB2ENR_SPI1EN;

    /* PA5/PA6/PA7 -> alternate function mode (MODER = 10), AF5 (SPI1) */
    for (uint32_t pin = 5; pin <= 7; pin++) {
        GPIOA->MODER &= ~(3U << (pin * 2));
        GPIOA->MODER |=  (2U << (pin * 2));
        GPIOA->OSPEEDR |= (3U << (pin * 2));   /* high speed for sharp clock/data edges */
        GPIOA->AFR[0] &= ~(0xFU << (pin * 4));
        GPIOA->AFR[0] |=  (5U << (pin * 4));
    }

    /* Pull-up on MISO so it doesn't float while the slave is deselected */
    GPIOA->PUPDR &= ~(3U << (6 * 2));
    GPIOA->PUPDR |=  (1U << (6 * 2));

    /* CS (PA4): drive high BEFORE making it an output, so it never glitches
     * low during init and accidentally selects the IMU. */
    GPIOA->BSRR = (1U << SPI1_CS_PIN);
    GPIOA->MODER &= ~(3U << (SPI1_CS_PIN * 2));
    GPIOA->MODER |=  (1U << (SPI1_CS_PIN * 2));   /* general-purpose output */
    GPIOA->OSPEEDR |= (3U << (SPI1_CS_PIN * 2));

    /* Reset SPI1 to its default state before configuring */
    RCC->APB2RSTR |= RCC_APB2RSTR_SPI1RST;
    RCC->APB2RSTR &= ~RCC_APB2RSTR_SPI1RST;

    SPI1->CR1 = 0;
    SPI1->CR2 = 0;
    SPI1->CR1 |= SPI_CR1_MSTR            /* master */
              |  SPI_CR1_BR_2 | SPI_CR1_BR_1  /* fPCLK2 / 128 = 656 kHz */
              |  SPI_CR1_SSM | SPI_CR1_SSI;   /* software NSS, internal high */
    /* CPOL=0, CPHA=0 (mode 0), DFF=0 (8-bit), LSBFIRST=0 (MSB first) are defaults. */
    SPI1->CR1 |= SPI_CR1_SPE;            /* enable last, after config is stable */
}

void spi1_cs_low(void)
{
    GPIOA->BSRR = (1U << (SPI1_CS_PIN + 16U));
}

void spi1_cs_high(void)
{
    GPIOA->BSRR = (1U << SPI1_CS_PIN);
}

uint8_t spi1_transfer(uint8_t tx)
{
    SPI1->DR = tx;                       /* writing DR starts the 8 clocks */
    while (!(SPI1->SR & SPI_SR_RXNE)) {
    }
    return (uint8_t)SPI1->DR;            /* reading DR clears RXNE */
}

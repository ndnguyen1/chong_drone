#ifndef SPI_H
#define SPI_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * SPI1 master driver (T004).
 *
 * Pins (AF5): SCK PA5, MISO PA6, MOSI PA7; CS PA4 as a software-driven GPIO.
 * Mode 0 (CPOL=0, CPHA=0), MSB first, 8-bit, software NSS.
 * Initial clock: PCLK2 (84 MHz) / 128 ~= 656 kHz (ICM-42688-P max is 24 MHz).
 */
void    spi1_init(void);
void    spi1_cs_low(void);
void    spi1_cs_high(void);

/* Clock one byte out on MOSI and return the byte clocked in on MISO. */
uint8_t spi1_transfer(uint8_t tx);

#ifdef __cplusplus
}
#endif

#endif /* SPI_H */

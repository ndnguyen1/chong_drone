#ifndef I2C1_H
#define I2C1_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    I2C1_OK = 0,
    I2C1_ERR_NACK,      /* slave did not acknowledge its address */
    I2C1_ERR_TIMEOUT,   /* flag wait timed out (bus stuck / no clock) */
} i2c1_status_t;

/*
 * I2C1 master driver (T006).
 * Pins (AF4): SCL PB8, SDA PB9 (open-drain, pull-ups).
 * Standard mode 100 kHz, 7-bit addressing.
 */
void i2c1_init(void);

/* Write len bytes to the 7-bit slave address addr.
 * len == 0 just checks that the device ACKs its address. */
i2c1_status_t i2c1_write(uint8_t addr, const uint8_t *data, uint32_t len);

/* Read len bytes from the 7-bit slave address addr, starting at register reg.
 * Sends reg (write phase), then a repeated START and reads len bytes. */
i2c1_status_t i2c1_read(uint8_t addr, uint8_t reg, uint8_t *data, uint32_t len);

#ifdef __cplusplus
}
#endif

#endif /* I2C1_H */

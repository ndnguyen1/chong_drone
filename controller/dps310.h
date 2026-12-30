#ifndef DPS310_H
#define DPS310_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * DPS310 barometer driver (T006) over I2C1.
 *
 * NOTE: the Infineon DPS310 datasheet is not yet in documentation/; register
 * addresses and the compensation formula are from known values and cross-checked
 * against Betaflight's barometer_dps310.c (MPL-2.0). VERIFY against the datasheet
 * before relying on the absolute pressure values.
 */
#define DPS310_PRODUCT_ID_VALUE 0x10U

typedef enum {
    DPS310_OK = 0,
    DPS310_ERR_I2C,      /* NACK/timeout on the I2C1 bus */
    DPS310_ERR_ID,       /* no DPS310 ACKed or product ID != 0x10 */
    DPS310_ERR_NOT_READY,/* measurement results not ready yet */
} dps310_status_t;

/* Probe (0x77, then 0x76), reset, read calibration, start continuous P+T. */
dps310_status_t dps310_init(void);

/* Read compensated pressure (hPa) and temperature (degC). */
dps310_status_t dps310_read(float *pressure_hpa, float *temperature_c);

/* Values captured during init (0 if init failed). */
uint8_t dps310_i2c_address(void);
uint8_t dps310_product_id(void);

#ifdef __cplusplus
}
#endif

#endif /* DPS310_H */

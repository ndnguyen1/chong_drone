#ifndef ICM42688_H
#define ICM42688_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ICM42688_WHO_AM_I        0x75U
#define ICM42688_WHO_AM_I_VALUE  0x47U

/*
 * Chosen full-scale ranges and output data rate (T005):
 *   gyro  +/-2000 dps  -> 16.4 LSB/(deg/s)
 *   accel +/-8 g       -> 4096 LSB/g
 *   ODR   100 Hz for both gyro and accel
 */
#define ICM42688_GYRO_FS_SEL     0U     /* 000 = +/-2000 dps */
#define ICM42688_ACCEL_FS_SEL    1U     /* 001 = +/-8 g */
#define ICM42688_ODR_CODE        8U     /* 1000 = 100 Hz */

#define ICM42688_GYRO_LSB_PER_DPS  16.4f
#define ICM42688_ACCEL_LSB_PER_G   4096.0f

typedef struct {
    int16_t temp_raw;    /* TEMP_DATA, 132.48 LSB/degC, offset +25 C */
    int16_t accel_x;     /* raw counts in sensor axes */
    int16_t accel_y;
    int16_t accel_z;
    int16_t gyro_x;
    int16_t gyro_y;
    int16_t gyro_z;
} icm42688_raw_t;

/* Identity register check; returns the raw WHO_AM_I byte (expect 0x47). */
uint8_t icm42688_who_am_i(void);

/* Soft-reset, configure ranges/ODR, enable gyro + accel in low-noise mode. */
void icm42688_init(void);

/* Burst-read temp + accel + gyro (14 bytes starting at 0x1D). */
void icm42688_read_raw(icm42688_raw_t *out);

/* Raw counts -> physical units. */
float icm42688_gyro_to_dps(int16_t raw);
float icm42688_accel_to_g(int16_t raw);
float icm42688_temp_to_c(int16_t raw);

#ifdef __cplusplus
}
#endif

#endif /* ICM42688_H */

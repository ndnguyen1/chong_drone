/*
 * ICM-42688-P sensor driver (T004 identity check, T005 configure + read).
 *
 * SPI framing: first byte = register address; bit 7 = 1 for read, 0 for write.
 * The sensor drives the register value on MISO during the next 8 clocks,
 * which we provide by sending a dummy 0x00 byte. Burst reads simply keep
 * clocking bytes (0x00) while CS stays low; addresses auto-increment.
 *
 * Data registers are big-endian signed 16-bit: high byte first.
 * Values are reported in the sensor's own axes; Betaflight's board alignment
 * (CW90_DEG) is a flight-control mapping and is not applied here.
 */

#include "spi.h"
#include "delay.h"
#include "icm42688.h"

#define ICM42688_SPI_READ        0x80U
#define ICM42688_SPI_WRITE       0x00U

#define ICM42688_REG_DEVICE_CONFIG  0x01U
#define ICM42688_REG_PWR_MGMT0      0x4EU
#define ICM42688_REG_GYRO_CONFIG0   0x4FU
#define ICM42688_REG_ACCEL_CONFIG0  0x50U
#define ICM42688_REG_TEMP_DATA1     0x1DU

#define ICM42688_DEVICE_CONFIG_SOFT_RESET  0x01U

/* PWR_MGMT0: GYRO_MODE = 11 (LN) in bits 3:2, ACCEL_MODE = 11 (LN) in bits 1:0 */
#define ICM42688_PWR_MGMT0_LN              0x0FU

#define ICM42688_GYRO_CONFIG0_VAL  ((uint8_t)((ICM42688_GYRO_FS_SEL << 5) | ICM42688_ODR_CODE))
#define ICM42688_ACCEL_CONFIG0_VAL ((uint8_t)((ICM42688_ACCEL_FS_SEL << 5) | ICM42688_ODR_CODE))

static uint8_t icm42688_read_reg(uint8_t reg)
{
    spi1_cs_low();
    spi1_transfer((uint8_t)(reg | ICM42688_SPI_READ));
    uint8_t val = spi1_transfer(0x00);
    spi1_cs_high();
    return val;
}

static void icm42688_write_reg(uint8_t reg, uint8_t val)
{
    spi1_cs_low();
    spi1_transfer((uint8_t)(reg | ICM42688_SPI_WRITE));
    spi1_transfer(val);
    spi1_cs_high();
}

static void icm42688_read_regs(uint8_t reg, uint8_t *buf, uint32_t len)
{
    spi1_cs_low();
    spi1_transfer((uint8_t)(reg | ICM42688_SPI_READ));
    for (uint32_t i = 0; i < len; i++) {
        buf[i] = spi1_transfer(0x00);
    }
    spi1_cs_high();
}

uint8_t icm42688_who_am_i(void)
{
    return icm42688_read_reg(ICM42688_WHO_AM_I);
}

void icm42688_init(void)
{
    /* Soft reset -> known register state; wait >= 1 ms before next access. */
    icm42688_write_reg(ICM42688_REG_DEVICE_CONFIG, ICM42688_DEVICE_CONFIG_SOFT_RESET);
    delay_ms(2);

    /* Configure ranges/ODR while sensors are still off. */
    icm42688_write_reg(ICM42688_REG_GYRO_CONFIG0, ICM42688_GYRO_CONFIG0_VAL);
    icm42688_write_reg(ICM42688_REG_ACCEL_CONFIG0, ICM42688_ACCEL_CONFIG0_VAL);

    /* Power on gyro + accel in low-noise mode, temperature sensor enabled. */
    icm42688_write_reg(ICM42688_REG_PWR_MGMT0, ICM42688_PWR_MGMT0_LN);

    /* Datasheet: no register writes for 200 us after OFF->ON transition;
     * gyro must be on at least 45 ms before its data is valid. */
    delay_ms(50);
}

static int16_t be16(const uint8_t *p)
{
    return (int16_t)(((uint16_t)p[0] << 8) | p[1]);
}

void icm42688_read_raw(icm42688_raw_t *out)
{
    uint8_t b[14];
    /* TEMP (2), ACCEL X/Y/Z (6), GYRO X/Y/Z (6) = 14 bytes from 0x1D..0x2A */
    icm42688_read_regs(ICM42688_REG_TEMP_DATA1, b, sizeof(b));

    out->temp_raw = be16(&b[0]);
    out->accel_x  = be16(&b[2]);
    out->accel_y  = be16(&b[4]);
    out->accel_z  = be16(&b[6]);
    out->gyro_x   = be16(&b[8]);
    out->gyro_y   = be16(&b[10]);
    out->gyro_z   = be16(&b[12]);
}

float icm42688_gyro_to_dps(int16_t raw)
{
    return (float)raw / ICM42688_GYRO_LSB_PER_DPS;
}

float icm42688_accel_to_g(int16_t raw)
{
    return (float)raw / ICM42688_ACCEL_LSB_PER_G;
}

float icm42688_temp_to_c(int16_t raw)
{
    return (float)raw / 132.48f + 25.0f;
}

/*
 * DPS310 barometer driver (T006) over I2C1.
 *
 * Register map and compensation formula are from known values, cross-checked
 * against Betaflight's barometer_dps310.c; VERIFY against the Infineon datasheet
 * once it is added to documentation/.
 *
 * Configuration: 32 Hz, 16x oversampling for pressure and temperature,
 * CFG_REG P_SHIFT/T_SHIFT set (required for oversampling > 8x), continuous
 * pressure + temperature measurement.
 */

#include "i2c1.h"
#include "delay.h"
#include "dps310.h"

#define DPS310_I2C_ADDR_A       0x77U
#define DPS310_I2C_ADDR_B       0x76U

#define DPS310_REG_PSR_B2       0x00U   /* pressure raw [23:16] */
#define DPS310_REG_TMP_B2       0x03U   /* temperature raw [23:16] */
#define DPS310_REG_PRS_CFG      0x06U
#define DPS310_REG_TMP_CFG      0x07U
#define DPS310_REG_MEAS_CFG     0x08U
#define DPS310_REG_CFG_REG      0x09U
#define DPS310_REG_RESET        0x0CU
#define DPS310_REG_PRODUCT_ID   0x0DU
#define DPS310_REG_COEF         0x10U   /* 18 bytes: 0x10..0x21 */
#define DPS310_REG_COEF_SRCE    0x28U

#define DPS310_RESET_SOFT_RST   0x09U   /* bitfield value to trigger reset */

#define DPS310_MEAS_CFG_COEF_RDY    (1U << 7)
#define DPS310_MEAS_CFG_SENSOR_RDY  (1U << 6)
#define DPS310_MEAS_CFG_TMP_RDY     (1U << 5)
#define DPS310_MEAS_CFG_PRS_RDY     (1U << 4)
#define DPS310_MEAS_CFG_CONT_PT     0x07U   /* continuous pressure + temperature */

#define DPS310_CFG_RATE_32HZ        0x50U   /* bits 6:4 = 101 */
#define DPS310_CFG_PRC_16           0x04U   /* bits 3:0 = 0100 */
#define DPS310_TMP_CFG_TMP_EXT      0x80U   /* temp sensor select, matches COEF_SRCE[7] */
#define DPS310_CFG_SHIFT_P          0x04U   /* CFG_REG bit 2: P_SHIFT */
#define DPS310_CFG_SHIFT_T          0x08U   /* CFG_REG bit 3: T_SHIFT */
#define DPS310_COEF_SRCE_TMP        0x80U

#define DPS310_SCALE_16X            253952.0f  /* Table 9 scaling for 16x oversampling */

static uint8_t dev_addr;
static uint8_t product_id;

/* Calibration coefficients (see datasheet section 8.11 / 4.9) */
static int32_t c0, c1;
static int32_t c00, c10, c20, c30, c01, c11, c21;

static int32_t twos_complement(uint32_t raw, uint8_t bits)
{
    uint32_t sign = 1UL << (bits - 1U);
    if (raw & sign) {
        return (int32_t)raw - (int32_t)(1UL << bits);
    }
    return (int32_t)raw;
}

static i2c1_status_t write_reg(uint8_t reg, uint8_t val)
{
    uint8_t buf[2] = { reg, val };
    return i2c1_write(dev_addr, buf, sizeof(buf));
}

static dps310_status_t read_regs(uint8_t reg, uint8_t *buf, uint32_t len)
{
    return (i2c1_read(dev_addr, reg, buf, len) == I2C1_OK) ? DPS310_OK : DPS310_ERR_I2C;
}

static dps310_status_t write_reg_checked(uint8_t reg, uint8_t val)
{
    return (write_reg(reg, val) == I2C1_OK) ? DPS310_OK : DPS310_ERR_I2C;
}

static void read_coefficients(const uint8_t *coef)
{
    /* 0x10/0x11 c0[11:4], 0x11 c0[3:0] | c1[11:8], 0x12 c1[7:0] */
    c0 = twos_complement(((uint32_t)coef[0] << 4) | ((uint32_t)coef[1] >> 4), 12);
    c1 = twos_complement((((uint32_t)coef[1] & 0x0FU) << 8) | coef[2], 12);

    /* 0x13..0x15 c00 (20-bit), 0x15..0x17 c10 (20-bit) */
    c00 = twos_complement(((uint32_t)coef[3] << 12) | ((uint32_t)coef[4] << 4)
                          | ((uint32_t)coef[5] >> 4), 20);
    c10 = twos_complement((((uint32_t)coef[5] & 0x0FU) << 16)
                          | ((uint32_t)coef[6] << 8) | coef[7], 20);

    /* 16-bit coefficients: c01, c11, c20, c21, c30 */
    c01 = twos_complement(((uint32_t)coef[8] << 8) | coef[9], 16);
    c11 = twos_complement(((uint32_t)coef[10] << 8) | coef[11], 16);
    c20 = twos_complement(((uint32_t)coef[12] << 8) | coef[13], 16);
    c21 = twos_complement(((uint32_t)coef[14] << 8) | coef[15], 16);
    c30 = twos_complement(((uint32_t)coef[16] << 8) | coef[17], 16);
}

dps310_status_t dps310_init(void)
{
    /* Probe both possible addresses; the first one that ACKs with ID 0x10 wins. */
    static const uint8_t addrs[2] = { DPS310_I2C_ADDR_A, DPS310_I2C_ADDR_B };
    int found = 0;
    for (unsigned i = 0; i < 2; i++) {
        uint8_t id = 0;
        dev_addr = addrs[i];
        if (i2c1_read(dev_addr, DPS310_REG_PRODUCT_ID, &id, 1) == I2C1_OK
            && id == DPS310_PRODUCT_ID_VALUE) {
            product_id = id;
            found = 1;
            break;
        }
    }
    if (!found) {
        return DPS310_ERR_ID;
    }

    /* Soft reset, then wait for coefficients + sensor initialization. */
    dps310_status_t st = write_reg_checked(DPS310_REG_RESET, DPS310_RESET_SOFT_RST);
    if (st != DPS310_OK) {
        return st;
    }
    delay_ms(40);

    uint8_t meas = 0;
    int ready = 0;
    for (unsigned i = 0; i < 100; i++) {
        st = read_regs(DPS310_REG_MEAS_CFG, &meas, 1);
        if (st != DPS310_OK) {
            return st;
        }
        if ((meas & (DPS310_MEAS_CFG_COEF_RDY | DPS310_MEAS_CFG_SENSOR_RDY))
            == (DPS310_MEAS_CFG_COEF_RDY | DPS310_MEAS_CFG_SENSOR_RDY)) {
            ready = 1;
            break;
        }
        delay_ms(1);
    }
    if (!ready) {
        return DPS310_ERR_ID;
    }

    /* Calibration coefficients: 18 bytes, read in two 9-byte bursts
     * (the chip can fail reading all 18 at once over I2C). */
    uint8_t coef[18];
    st = read_regs(DPS310_REG_COEF, coef, 9);
    if (st != DPS310_OK) {
        return st;
    }
    st = read_regs(DPS310_REG_COEF + 9U, coef + 9, 9);
    if (st != DPS310_OK) {
        return st;
    }
    read_coefficients(coef);

    /* Configure 32 Hz, 16x oversampling for pressure and temperature. */
    st = write_reg_checked(DPS310_REG_PRS_CFG,
                           DPS310_CFG_RATE_32HZ | DPS310_CFG_PRC_16);
    if (st != DPS310_OK) {
        return st;
    }

    uint8_t coef_srce = 0;
    st = read_regs(DPS310_REG_COEF_SRCE, &coef_srce, 1);
    if (st != DPS310_OK) {
        return st;
    }
    st = write_reg_checked(DPS310_REG_TMP_CFG,
                           DPS310_CFG_RATE_32HZ | DPS310_CFG_PRC_16
                           | (coef_srce & DPS310_COEF_SRCE_TMP));
    if (st != DPS310_OK) {
        return st;
    }

    /* Oversampling > 8x requires the result shift bits. */
    st = write_reg_checked(DPS310_REG_CFG_REG,
                           DPS310_CFG_SHIFT_P | DPS310_CFG_SHIFT_T);
    if (st != DPS310_OK) {
        return st;
    }

    /* Start continuous pressure + temperature measurements. */
    return write_reg_checked(DPS310_REG_MEAS_CFG, DPS310_MEAS_CFG_CONT_PT);
}

dps310_status_t dps310_read(float *pressure_hpa, float *temperature_c)
{
    uint8_t status = 0;
    dps310_status_t st = read_regs(DPS310_REG_MEAS_CFG, &status, 1);
    if (st != DPS310_OK) {
        return st;
    }
    if ((status & (DPS310_MEAS_CFG_PRS_RDY | DPS310_MEAS_CFG_TMP_RDY))
        != (DPS310_MEAS_CFG_PRS_RDY | DPS310_MEAS_CFG_TMP_RDY)) {
        return DPS310_ERR_NOT_READY;
    }

    /* 6 bytes: PSR_B2..B0 then TMP_B2..B0, 24-bit signed big-endian. */
    uint8_t b[6];
    st = read_regs(DPS310_REG_PSR_B2, b, sizeof(b));
    if (st != DPS310_OK) {
        return st;
    }

    int32_t praw = twos_complement(((uint32_t)b[0] << 16) | ((uint32_t)b[1] << 8) | b[2], 24);
    int32_t traw = twos_complement(((uint32_t)b[3] << 16) | ((uint32_t)b[4] << 8) | b[5], 24);

    float praw_sc = (float)praw / DPS310_SCALE_16X;
    float traw_sc = (float)traw / DPS310_SCALE_16X;

    /* Datasheet section 4.9.1: compensated pressure (Pa). */
    float p = (float)c00
            + praw_sc * ((float)c10 + praw_sc * ((float)c20 + praw_sc * (float)c30))
            + traw_sc * (float)c01
            + traw_sc * praw_sc * ((float)c11 + praw_sc * (float)c21);

    /* Datasheet section 4.9.2: compensated temperature (degC). */
    float t = (float)c0 * 0.5f + (float)c1 * traw_sc;

    *pressure_hpa = p / 100.0f;
    *temperature_c = t;
    return DPS310_OK;
}

uint8_t dps310_i2c_address(void)
{
    return dev_addr;
}

uint8_t dps310_product_id(void)
{
    return product_id;
}

/*
 * I2C1 master driver (T006) — polling, standard mode 100 kHz, 7-bit addressing.
 *
 * Pins: PB8 = SCL, PB9 = SDA, AF4, open-drain (the bus is pulled high by
 * pull-up resistors; devices only pull low).
 *
 * Timing (RM0090 27.6.8/27.6.9, I2C1 on APB1 = 42 MHz):
 *   CR2.FREQ = PCLK1 / 1 MHz = 42
 *   CCR      = PCLK1 / (2 * 100 kHz) = 210   (T_high = T_low = CCR * Tpclk1)
 *   TRISE    = 1000 ns / Tpclk1 + 1   = 43   (Sm max SCL rise time 1000 ns)
 *
 * Every flag wait has a timeout so a missing sensor returns an error instead
 * of hanging the loop.
 */

#include "stm32f4xx.h"
#include "i2c1.h"

#define I2C1_TIMEOUT   100000U
#define I2C1_SCL_HZ    100000U

static uint32_t pclk1_hz(void)
{
    /* PPRE1 encoding: 0xx = /1, 100 = /2, 101 = /4, 110 = /8, 111 = /16 */
    static const uint8_t shift[8] = {0, 0, 0, 0, 1, 2, 3, 4};
    uint32_t ppre1 = (RCC->CFGR & RCC_CFGR_PPRE1) >> RCC_CFGR_PPRE1_Pos;
    return SystemCoreClock >> shift[ppre1];
}

void i2c1_init(void)
{
    /* Enable GPIOB and I2C1 clocks (I2C1 is on APB1) */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;
    RCC->APB1ENR |= RCC_APB1ENR_I2C1EN;

    /* PB8 (SCL), PB9 (SDA): AF4, open-drain, pull-up, high speed.
     * Open-drain: the pin can only pull low; the pull-up makes the high level,
     * so no device can ever drive the line high and fight another device. */
    for (uint32_t pin = 8; pin <= 9; pin++) {
        GPIOB->MODER &= ~(3U << (pin * 2));
        GPIOB->MODER |=  (2U << (pin * 2));
        GPIOB->OTYPER |= (1U << pin);
        GPIOB->OSPEEDR |= (3U << (pin * 2));
        GPIOB->PUPDR &= ~(3U << (pin * 2));
        GPIOB->PUPDR |=  (1U << (pin * 2));
        GPIOB->AFR[1] &= ~(0xFU << ((pin - 8U) * 4U));
        GPIOB->AFR[1] |=  (4U << ((pin - 8U) * 4U));
    }

    /* Reset I2C1 to its default state */
    RCC->APB1RSTR |= RCC_APB1RSTR_I2C1RST;
    RCC->APB1RSTR &= ~RCC_APB1RSTR_I2C1RST;

    uint32_t pclk1 = pclk1_hz();
    uint32_t freq_mhz = pclk1 / 1000000U;

    I2C1->CR1 = 0;                                          /* PE = 0 while configuring */
    I2C1->CR2 = (freq_mhz << I2C_CR2_FREQ_Pos) & I2C_CR2_FREQ;
    I2C1->CCR = pclk1 / (2U * I2C1_SCL_HZ);                 /* F/S = 0: standard mode */
    I2C1->TRISE = freq_mhz + 1U;
    /* Note: I2C_FLTR exists only on F42xxx/F43xxx; F405 has analog filter always on. */

    I2C1->CR1 |= I2C_CR1_ACK;                               /* ACK received bytes */
    I2C1->CR1 |= I2C_CR1_PE;                                /* enable last */
}

/* ---- low-level helpers --------------------------------------------------- */

/* Wait until all bits in mask are set in SR1; returns 1 on success, 0 on timeout. */
static int wait_sr1_set(uint32_t mask)
{
    uint32_t timeout = I2C1_TIMEOUT;
    while ((I2C1->SR1 & mask) != mask) {
        if (--timeout == 0) {
            return 0;
        }
    }
    return 1;
}

static i2c1_status_t wait_idle(void)
{
    uint32_t timeout = I2C1_TIMEOUT;
    while (I2C1->SR2 & I2C_SR2_BUSY) {
        if (--timeout == 0) {
            return I2C1_ERR_TIMEOUT;
        }
    }
    return I2C1_OK;
}

/* Clear ADDR: read SR1 then SR2 (RM0090 EV6) */
static void clear_addr(void)
{
    (void)I2C1->SR1;
    (void)I2C1->SR2;
}

static i2c1_status_t start(void)
{
    I2C1->CR1 |= I2C_CR1_START;
    /* SB is cleared by reading SR1 then writing DR (caller writes DR next) */
    if (!wait_sr1_set(I2C_SR1_SB)) {
        return I2C1_ERR_TIMEOUT;
    }
    return I2C1_OK;
}

static void stop_set(void)
{
    I2C1->CR1 |= I2C_CR1_STOP;
}

static void wait_busy_clear(void)
{
    uint32_t timeout = I2C1_TIMEOUT;
    while (I2C1->SR2 & I2C_SR2_BUSY) {
        if (--timeout == 0) {
            break;
        }
    }
}

static void stop(void)
{
    stop_set();
    wait_busy_clear();
}

/* Wait for the address phase to finish (ADDR set = ACK) or fail (AF = NACK).
 * Does NOT clear ADDR, so the caller can adjust ACK/POS first (needed for reads). */
static i2c1_status_t wait_addr_flag(void)
{
    uint32_t timeout = I2C1_TIMEOUT;
    for (;;) {
        uint32_t sr1 = I2C1->SR1;
        if (sr1 & I2C_SR1_ADDR) {
            return I2C1_OK;
        }
        if (sr1 & I2C_SR1_AF) {
            I2C1->SR1 &= ~I2C_SR1_AF;   /* AF is cleared by writing 0 */
            stop();
            return I2C1_ERR_NACK;
        }
        if (--timeout == 0) {
            stop();
            return I2C1_ERR_TIMEOUT;
        }
    }
}

/* Abort a read: generate STOP and restore ACK/POS to idle settings. */
static i2c1_status_t read_abort(i2c1_status_t st)
{
    stop();
    I2C1->CR1 |= I2C_CR1_ACK;
    I2C1->CR1 &= ~I2C_CR1_POS;
    return st;
}

/* ---- public API ---------------------------------------------------------- */

i2c1_status_t i2c1_write(uint8_t addr, const uint8_t *data, uint32_t len)
{
    i2c1_status_t st = wait_idle();
    if (st != I2C1_OK) {
        return st;
    }

    st = start();
    if (st != I2C1_OK) {
        return st;
    }

    I2C1->DR = (uint8_t)(addr << 1);    /* 7-bit address, R/W = 0 (write) */
    st = wait_addr_flag();
    if (st != I2C1_OK) {
        return st;
    }
    clear_addr();

    if (len == 0) {
        stop();
        return I2C1_OK;
    }

    for (uint32_t i = 0; i < len; i++) {
        if (!wait_sr1_set(I2C_SR1_TXE)) {
            stop();
            return I2C1_ERR_TIMEOUT;
        }
        I2C1->DR = data[i];
    }

    /* EV8_2: wait for the last byte to leave the shift register before STOP */
    if (!wait_sr1_set(I2C_SR1_TXE | I2C_SR1_BTF)) {
        stop();
        return I2C1_ERR_TIMEOUT;
    }
    stop();
    return I2C1_OK;
}

i2c1_status_t i2c1_read(uint8_t addr, uint8_t reg, uint8_t *data, uint32_t len)
{
    if (len == 0) {
        return I2C1_OK;
    }

    i2c1_status_t st = wait_idle();
    if (st != I2C1_OK) {
        return st;
    }

    /* Phase 1: write the register address to the slave */
    st = start();
    if (st != I2C1_OK) {
        return st;
    }
    I2C1->DR = (uint8_t)(addr << 1);    /* R/W = 0 (write) */
    st = wait_addr_flag();
    if (st != I2C1_OK) {
        return st;
    }
    clear_addr();

    if (!wait_sr1_set(I2C_SR1_TXE)) {
        stop();
        return I2C1_ERR_TIMEOUT;
    }
    I2C1->DR = reg;
    if (!wait_sr1_set(I2C_SR1_BTF)) {    /* register byte fully sent */
        stop();
        return I2C1_ERR_TIMEOUT;
    }

    /* Phase 2: repeated START, then read */
    st = start();
    if (st != I2C1_OK) {
        return st;
    }
    I2C1->DR = (uint8_t)((addr << 1) | 1U);  /* R/W = 1 (read) */
    st = wait_addr_flag();
    if (st != I2C1_OK) {
        return st;
    }

    if (len == 1) {
        /* 1-byte read: disable ACK before clearing ADDR, then STOP */
        I2C1->CR1 &= ~I2C_CR1_ACK;
        clear_addr();
        stop_set();
        if (!wait_sr1_set(I2C_SR1_RXNE)) {
            return read_abort(I2C1_ERR_TIMEOUT);
        }
        data[0] = (uint8_t)I2C1->DR;
        wait_busy_clear();
        I2C1->CR1 |= I2C_CR1_ACK;
        return I2C1_OK;
    }

    if (len == 2) {
        /* 2-byte read (RM0090): ACK low + POS high before clearing ADDR */
        I2C1->CR1 &= ~I2C_CR1_ACK;
        I2C1->CR1 |= I2C_CR1_POS;
        clear_addr();
        if (!wait_sr1_set(I2C_SR1_BTF)) {
            return read_abort(I2C1_ERR_TIMEOUT);
        }
        stop_set();
        data[0] = (uint8_t)I2C1->DR;
        if (!wait_sr1_set(I2C_SR1_RXNE)) {
            return read_abort(I2C1_ERR_TIMEOUT);
        }
        data[1] = (uint8_t)I2C1->DR;
        wait_busy_clear();
        I2C1->CR1 &= ~I2C_CR1_POS;
        I2C1->CR1 |= I2C_CR1_ACK;
        return I2C1_OK;
    }

    /* N > 2 bytes (RM0090): read N-3 bytes normally, then handle last 3 */
    clear_addr();

    uint32_t i = 0;
    while (i < len - 3U) {
        if (!wait_sr1_set(I2C_SR1_RXNE)) {
            return read_abort(I2C1_ERR_TIMEOUT);
        }
        data[i++] = (uint8_t)I2C1->DR;
    }

    /* data[N-2] in DR, data[N-1] in shift register */
    if (!wait_sr1_set(I2C_SR1_BTF)) {
        return read_abort(I2C1_ERR_TIMEOUT);
    }
    I2C1->CR1 &= ~I2C_CR1_ACK;           /* NACK the final byte */
    data[i++] = (uint8_t)I2C1->DR;       /* data[N-2] */

    /* data[N-1] in DR, data[N] in shift register */
    if (!wait_sr1_set(I2C_SR1_BTF)) {
        return read_abort(I2C1_ERR_TIMEOUT);
    }
    stop_set();
    data[i++] = (uint8_t)I2C1->DR;       /* data[N-1] */
    if (!wait_sr1_set(I2C_SR1_RXNE)) {
        return read_abort(I2C1_ERR_TIMEOUT);
    }
    data[i++] = (uint8_t)I2C1->DR;       /* data[N] */
    wait_busy_clear();
    I2C1->CR1 |= I2C_CR1_ACK;
    return I2C1_OK;
}

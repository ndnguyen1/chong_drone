/*
 * SpeedyBee F405 V4 — bare-metal bring-up
 *
 * Clock: 8 MHz HSE -> PLL -> 168 MHz SYSCLK (clock_init()).
 * Hardware from Betaflight target config (documentation/speedybee_f405_v4):
 *   USART1 TX = PA9 (AF7)    -> header pad "T1", use a USB-TTL adapter
 *   IMU (ICM-42688-P) SPI1: SCK PA5, MISO PA6, MOSI PA7, CS PA4, EXTI PC4
 *   BARO (DPS310)     I2C1: SCL PB8, SDA PB9
 */

#include <stdio.h>
#include "stm32f4xx.h"
#include "clock.h"
#include "uart.h"
#include "spi.h"
#include "icm42688.h"
#include "i2c1.h"
#include "dps310.h"
#include "delay.h"

/* Provided normally by crti.o (skipped by -nostartfiles); __libc_init_array
 * in the startup code calls it. Nothing to do before main() runs. */
void _init(void)
{
}

/* ==========================================================================
 * Application entry
 * ========================================================================== */

int main(void)
{
    clock_init();   /* 8 MHz HSE -> PLL -> 168 MHz SYSCLK */
    uart1_init();

    uart1_puts("SpeedyBee F405 V4 bare-metal boot OK\n");
    printf("SYSCLK = %lu Hz\n", (unsigned long)SystemCoreClock);

    spi1_init();
    uint8_t who = icm42688_who_am_i();
    printf("ICM-42688-P WHO_AM_I = 0x%02X (%s)\n", (unsigned)who,
           who == ICM42688_WHO_AM_I_VALUE ? "OK" : "unexpected");

    icm42688_init();
    printf("ICM-42688-P configured: gyro +/-2000 dps, accel +/-8 g, ODR 100 Hz\r\n");

    i2c1_init();
    dps310_status_t baro_init = dps310_init();
    if (baro_init == DPS310_OK) {
        printf("DPS310 product ID = 0x%02X at I2C addr 0x%02X\r\n",
               (unsigned)dps310_product_id(), (unsigned)dps310_i2c_address());
    } else {
        printf("DPS310 init failed (status %d)\r\n", (int)baro_init);
    }

    /* T005/T006: print live IMU + baro at ~10 Hz (combined loop is T007). */
    while (1) {
        icm42688_raw_t raw;
        icm42688_read_raw(&raw);
        printf("IMU gx=%8.2f gy=%8.2f gz=%8.2f dps  "
               "ax=%7.3f ay=%7.3f az=%7.3f g  t=%.1f C\r\n",
               icm42688_gyro_to_dps(raw.gyro_x),
               icm42688_gyro_to_dps(raw.gyro_y),
               icm42688_gyro_to_dps(raw.gyro_z),
               icm42688_accel_to_g(raw.accel_x),
               icm42688_accel_to_g(raw.accel_y),
               icm42688_accel_to_g(raw.accel_z),
               icm42688_temp_to_c(raw.temp_raw));

        if (baro_init == DPS310_OK) {
            float pressure_hpa, baro_temp_c;
            dps310_status_t st = dps310_read(&pressure_hpa, &baro_temp_c);
            if (st == DPS310_OK) {
                printf("BARO p=%.2f hPa  t=%.2f C\r\n", pressure_hpa, baro_temp_c);
            } else {
                printf("BARO read status %d\r\n", (int)st);
            }
        }
        delay_ms(100);
    }
}

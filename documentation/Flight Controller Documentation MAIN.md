The purpose of this repo is to build our own flight controller from bare metal, no beta flight. This is a stepping stone to being able to do more complex things, being able to understand and edit the underlying code means greater interoperability and customisability. 

# Mermaid Chart
```mermaid
flowchart TD
    subgraph BOOT["1. Boot &amp; board bring-up (main.c)"]
        PWR(["Power-on / reset<br/>SP from 0x08000000, jump to Reset_Handler"]) --> CLK["clock_init()<br/>HSE 8 MHz → PLL → 168 MHz<br/>APB1 42 MHz, APB2 84 MHz"]
        CLK --> UART["uart1_init()  PA9 AF7<br/>115200 8N1, BRR from PCLK2"]
        UART --> BAN["print boot banner<br/>(USB-TTL adapter on pad T1)"]
    end

    subgraph IMU["2. IMU init — ICM-42688-P on SPI1"]
        SPI["spi1_init()<br/>PA5/6/7 AF5, CS PA4 GPIO<br/>mode 0, 8-bit, ~656 kHz"]
        SPI --> WHO{"icm42688_who_am_i()<br/>read 0x75"}
        WHO -->|"0x47 → OK, else warn"| RST
        RST["soft reset: DEVICE_CONFIG 0x01 = 0x01<br/>wait 2 ms"] --> CFG["GYRO_CONFIG0 0x4F = ±2000 dps @ 100 Hz<br/>ACCEL_CONFIG0 0x50 = ±8 g @ 100 Hz"]
        CFG --> ON["PWR_MGMT0 0x4E = 0x0F<br/>gyro LN + accel LN + temp on"]
        ON --> SETTLE["wait 50 ms<br/>(45 ms gyro startup)"]
    end

    subgraph BARO["3. Barometer init — DPS310 on I2C1"]
        I2C["i2c1_init()<br/>PB8 SCL / PB9 SDA AF4<br/>open-drain, 100 kHz"]
        I2C --> PROBE{"dps310_init()<br/>probe 0x77 then 0x76<br/>PRODUCT_ID 0x0D == 0x10?"}
        PROBE -->|"no → init failed"| DONE_B["baro stays disabled"]
        PROBE -->|"yes → found"| BRST["soft reset 0x0C = 0x09<br/>wait 40 ms"]
        BRST --> RDY["poll MEAS_CFG 0x08 for<br/>COEF_RDY + SENSOR_RDY"]
        RDY --> COEF["read 18 calibration bytes 0x10–0x21<br/>in two 9-byte bursts → c0,c1,c00…c30"]
        COEF --> BC["PRS_CFG 0x06 = 0x54 (32 Hz, 16×)<br/>TMP_CFG 0x07 = 0x54 | TMP_EXT<br/>CFG_REG 0x09 = 0x0C (result shift)"]
        BC --> GO["MEAS_CFG 0x08 = 0x07<br/>continuous pressure + temperature"]
    end

    BAN --> SPI
    BAN --> I2C
    SETTLE --> LOOP_START
    DONE_B --> LOOP_START

    subgraph LOOP["4. Main loop — every 100 ms (10 Hz)"]
        LOOP_START["icm42688_read_raw()"] --> BURST["SPI burst read 14 bytes from 0x1D<br/>TEMP(2) ACCEL(6) GYRO(6)<br/>big-endian signed 16-bit"]
        BURST --> CONV["convert raw → units<br/>gyro ÷16.4 dps · accel ÷4096 g<br/>temp ÷132.48 + 25 °C"]
        CONV --> PRINT_IMU["printf IMU line"]
        PRINT_IMU --> HAVEB{"baro init OK?"}
        HAVEB -->|"no"| WAIT
        HAVEB -->|"yes"| BSTAT["poll MEAS_CFG 0x08<br/>PRS_RDY + TMP_RDY?"]
        BSTAT -->|"not ready"| PRINT_ERR["print status"]
        BSTAT -->|"ready"| BBURST["I2C burst read 6 bytes from 0x00<br/>24-bit signed P and T"]
        BBURST --> COMP["compensate with coefficients<br/>pressure formula / 100 → hPa<br/>temp = c0/2 + c1·Traw_sc"]
        COMP --> PRINT_BARO["printf BARO line"]
        PRINT_BARO --> WAIT["delay_ms(100)"]
        PRINT_ERR --> WAIT
        WAIT --> LOOP_START
    end

    UART -.-> OUT["USART1 TX → T1 pad → USB-TTL → Mac terminal<br/>ASCII text lines"]
    PRINT_IMU -.-> OUT
    PRINT_BARO -.-> OUT
```

- Board and boot init
	- power on/SP handler
		- 0x08000000 holds the address of the pointer to the stack pointer (SP) which tells the CPU where the end of the stack in memory is. 
	- clock_init()
		- the chip crystal runs at 8MHz which, when multiplied by PPL, is brought up to 168MHz. this is then used to divide into two different clocks, apb1 at 42 mhz and apb2 at 84 mhz and different peripherals will use different timers. for example, the i2c will work on apb1 and spi will work on apb2, and this is just the way that the chip is designed. 
	- uart_init()
		- end up choosing 115,200 baud because it's a very common rate for telemetry to use, 8N1 means that we have one start bit, eight data bits, no parity bit and one stop bit which is 10 bits per character which is about 11,500 characters per second slash per telemetry update which happens at 10hz
- IMU init
	- spi_init()
		- PA5, 6, 7: pin 5, 6, 7 on register A represent our clock, our rx and our tx 
		- AF5: connects those pins to SPI1's hardware
		- CS PA4:  chip select is on register A pin 4. 
			- The line that the cpu will draw low in order to tell the peripheral device that it's being talked to. 
		- GPIO mode 0: clock is low by default and ticks on a rising edge.\
	- icm42688_who_am_i()
		- checks if the ICM address 0x75 which should return the chips ID: 0x47
		- checks if the chip is okay
	- device_config 0x11
		- NEED TO FIX: CHANGE DEVICE CONFIG FROM 0X01 TO 0X11
		- only 2 bits matter: 0 and 4
			- bit 0: `SOFT_RESET_CONFIG` write 1 to reset the imu, wait 1ms before accessing another register
			- bit 4: `SPI_MODE` - we set ours to 0, determines when the clock ticks
				- 0: rising first edge
				- 1: falling second edge
				- 2: falling first edge 
				- 3: rising second edge
	- GYRO_CONFIG0 0x4F and ACCEL_CONFIG0 0x50 
		- bits 7-5: range
		- bit 4: reserved 
		- bit 3-1: update rate
		- Gyro is 0x08 for ±2,000°/s at 100 Hz
		- Accel is 0x28 for ±8 g at 100hz
	- `PWR_MGMT0` 
		- bits 7-6: reserved
		- bit 5 = 0: temp sensor disable 
		- bit 4 = 0: idle, when 1, turns the osc off when not sensing 
		- bits 3-2 = 0b11 : turns gyro into low-noise mode 
		- bits 1-0 = 0b11 : turns accel into low-noise mode 
- Baro Init
	- i2c1_init()
		- sets pb8 to SCL and PB9 to SDA
		- af4 sets the pins to i2c bus lines 
	- dps310_init()probe 0x77 then 0x76PRODUCT_ID 0x0D ==0x10?
		- NEED TO VERIFY: WE ARE UNSURE OF HOW THE SPEEDYBEEF405 HAS THE SDO PIN WIRED
			- if the SDO pin is wired high or dc, it should use 0x77 else 0x76. 
			- since were unsure, we'll probe both until one of them returns what were looking for `PRODUCT_ID` (`0x0D`) which should return `0x10` on init
	- soft reset 0x0C = 0x09
		- 0x0C looks for 0b1001 as a soft reset code
	- MEAS_CFG 0x08
		- bit 7 : factory calibration values ready 
		- bit 6 : sensors initialised
		- bit 5 : new temperature reading available
		- bit 4 : new pressure reading available
		- waiting for ```(meas & 0xC0) == 0xC0```
	- read 18 calibration bytes0x10–0x21in two 9-byte bursts →c0,c1,c00…c30
		- c0, c1 : 12 bits for temp
			- ```Temperature (°C) = c0 / 2 + c1 × T```
		- c00, c10 : 20 bits for pressure
		- c01, c11, c20, c21, c30 : 16 bits for pressure
			- ```
			  Pressure (Pa) = c00
              + c10 × P
              + c20 × P²
              + c30 × P³
              + c01 × T
              + c11 × P × T
              + c21 × P² × T
                ```
	- `PRS_CFG 0x06 = 0x54`
		- bits 6-4 = 0b101 : request 32 samples per second 
		- bits 3-0 = 0b0100 : averages out 16 samples per reading output
	- `TMP_CFG 0x07 = 0x54 or 0xD4``
		- bit 7 
			- 0 : temperature source in the chip 
			- 1 : temperature source built into the pressure-sensing element
	- `CFG_REG 0x09 = 0x0C`
		- bit 3 : turns on temp result shift
		- bit 2 : turns on pressure result shift
		- shifting turns internal results from large numbers to smaller numbers, thereby preventing stack overflow. 
	- ```MEAS_CFG 0x08 = 0x07```
		- bits 0-2 = 1's means monitor both continuously
	- 
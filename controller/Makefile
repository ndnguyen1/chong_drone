# Bare-metal build for SpeedyBee F405 V4 (STM32F405RGT6)
# Usage: make [all] | make clean | make flash

PREFIX  ?= arm-none-eabi-
CC      := $(PREFIX)gcc
OBJCOPY := $(PREFIX)objcopy
SIZE    := $(PREFIX)size

BUILD   := build
TARGET  := $(BUILD)/firmware

# --- Sources ---------------------------------------------------------------
C_SOURCES   := main.c uart.c clock.c spi.c icm42688.c i2c1.c dps310.c delay.c system_stm32f4xx.c
ASM_SOURCES := startup_stm32f405xx.s

# --- Flags -----------------------------------------------------------------
CPU_FLAGS := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
DEFINES   := -DSTM32F405xx -DHSE_VALUE=8000000U

CFLAGS  := $(CPU_FLAGS) $(DEFINES) \
           -std=c11 -Og -g3 -Wall -Wextra -Wno-unused-parameter \
           -ffunction-sections -fdata-sections -MMD -MP \
           -ICMSIS/Include

ASFLAGS := $(CPU_FLAGS) $(DEFINES) -g3

LDFLAGS := $(CPU_FLAGS) -T linker.ld \
           -Wl,-Map=$(TARGET).map,--cref -Wl,--gc-sections \
           -Wl,--print-memory-usage \
           --specs=nano.specs --specs=nosys.specs -nostartfiles \
           -u _printf_float

# --- Objects ---------------------------------------------------------------
OBJECTS := $(addprefix $(BUILD)/,$(C_SOURCES:.c=.o)) \
           $(addprefix $(BUILD)/,$(ASM_SOURCES:.s=.o))
DEPS    := $(OBJECTS:.o=.d)

# --- Targets ---------------------------------------------------------------
.PHONY: all clean flash

all: $(TARGET).bin $(TARGET).elf

$(TARGET).elf: $(OBJECTS) linker.ld
	$(CC) $(OBJECTS) $(LDFLAGS) -o $@
	$(SIZE) $@

$(TARGET).bin: $(TARGET).elf
	$(OBJCOPY) -O binary $< $@

$(BUILD)/%.o: %.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: %.s | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD):
	mkdir -p $@

flash: $(TARGET).bin
	dfu-util -a 0 -s 0x08000000:leave -D $(TARGET).bin

clean:
	rm -rf $(BUILD)

-include $(DEPS)

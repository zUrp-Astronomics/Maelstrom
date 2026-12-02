CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
CFLAGS  = -mcpu=cortex-m3 -mthumb -Os -Wall -Wextra -ffunction-sections -fdata-sections -ffreestanding
LDFLAGS = -T cam87.ld -nostartfiles -Wl,--gc-sections -Wl,-Map=build/cam87.map -lgcc

all: build/cam87.bin
build/cam87.elf: cam87.c startup.c timing.S stm32f103.h cam87.ld
	mkdir -p build
	$(CC) $(CFLAGS) cam87.c startup.c timing.S $(LDFLAGS) -o $@
	arm-none-eabi-size $@
build/cam87.bin: build/cam87.elf
	$(OBJCOPY) -O binary $< $@
clean:
	rm -rf build

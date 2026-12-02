/* STM32F103C8T6. The firmware must stay below 0x08003C00: flash page 15 holds
 * the persistent settings and is erased by the firmware itself. */
MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 0x3C00
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 20K
}
_estack = ORIGIN(RAM) + LENGTH(RAM);
ENTRY(Reset_Handler)
SECTIONS
{
    .text : {
        KEEP(*(.isr_vector))
        *(.text*) *(.rodata*)
        . = ALIGN(4);
    } > FLASH
    .ARM.exidx : { *(.ARM.exidx*) } > FLASH
    _sidata = LOADADDR(.data);
    .data : { _sdata = .; *(.data*) . = ALIGN(4); _edata = .; } > RAM AT > FLASH
    .bss  : { _sbss = .; *(.bss*) *(COMMON) . = ALIGN(4); _ebss = .; } > RAM
}

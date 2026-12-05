/*
 * Linker script for STM32F103C8: 64 KiB FLASH @ 0x0800_0000, 20 KiB SRAM @ 0x2000_0000
 * Tells the linker WHERE each section of the program goes in memory.
 */
ENTRY(Reset_Handler)

MEMORY
{
  FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 64K
  RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 20K
}

_estack = ORIGIN(RAM) + LENGTH(RAM);    /* stack grows down from end of RAM */

SECTIONS
{
  /* Vector table MUST be first in flash (CPU reads SP and reset vector from here) */
  .isr_vector :
  {
    . = ALIGN(4);
    KEEP(*(.isr_vector))
    . = ALIGN(4);
  } > FLASH

  .text :
  {
    . = ALIGN(4);
    *(.text*)
    *(.rodata*)
    . = ALIGN(4);
  } > FLASH

  .ARM.exidx : { *(.ARM.exidx*) } > FLASH

  /* .data lives in RAM but its initial values are stored in FLASH (LMA) */
  _sidata = LOADADDR(.data);
  .data :
  {
    . = ALIGN(4);
    _sdata = .;
    *(.data*)
    . = ALIGN(4);
    _edata = .;
  } > RAM AT > FLASH

  .bss (NOLOAD) :
  {
    . = ALIGN(4);
    _sbss = .;
    *(.bss*)
    *(COMMON)
    . = ALIGN(4);
    _ebss = .;
  } > RAM

  /* Reserve 1 KiB minimum for the stack: link fails if RAM is too full */
  ._stack_check (NOLOAD) :
  {
    . = ALIGN(8);
    . = . + 0x400;
  } > RAM
}

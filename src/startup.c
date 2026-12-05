/*
 * startup.c - What runs BEFORE main() on a Cortex-M3.
 *
 * After reset the CPU does exactly two things in hardware:
 *   1. loads the Stack Pointer from address 0x0800_0000 (first word of the vector table)
 *   2. loads the PC from address 0x0800_0004 (Reset_Handler) and jumps there.
 * Everything else (copying .data, clearing .bss, calling main) is our job.
 */
#include <stdint.h>

/* Symbols created by the linker script (linker/stm32f103c8.ld) */
extern uint32_t _estack;          /* top of RAM                       */
extern uint32_t _sidata;          /* .data initial values (in FLASH)  */
extern uint32_t _sdata, _edata;   /* .data location in RAM            */
extern uint32_t _sbss,  _ebss;    /* .bss  location in RAM            */

int main(void);

void Reset_Handler(void);
void Default_Handler(void);

/* Weak aliases: if main.c defines a handler with the same name, that one wins. */
void NMI_Handler(void)          __attribute__((weak, alias("Default_Handler")));
void HardFault_Handler(void)    __attribute__((weak, alias("Default_Handler")));
void MemManage_Handler(void)    __attribute__((weak, alias("Default_Handler")));
void BusFault_Handler(void)     __attribute__((weak, alias("Default_Handler")));
void UsageFault_Handler(void)   __attribute__((weak, alias("Default_Handler")));
void SVC_Handler(void)          __attribute__((weak, alias("Default_Handler")));
void DebugMon_Handler(void)     __attribute__((weak, alias("Default_Handler")));
void PendSV_Handler(void)       __attribute__((weak, alias("Default_Handler")));
void SysTick_Handler(void)      __attribute__((weak, alias("Default_Handler")));
void USART1_IRQHandler(void)    __attribute__((weak, alias("Default_Handler")));
void EXTI15_10_IRQHandler(void) __attribute__((weak, alias("Default_Handler")));

/* 16 core exceptions + 60 peripheral IRQs (medium-density STM32F103) */
#define NUM_VECTORS (16 + 60)

__attribute__((section(".isr_vector"), used))
void (* const vector_table[NUM_VECTORS])(void) = {
    [0]  = (void (*)(void)) &_estack,   /* initial SP */
    [1]  = Reset_Handler,
    [2]  = NMI_Handler,
    [3]  = HardFault_Handler,
    [4]  = MemManage_Handler,
    [5]  = BusFault_Handler,
    [6]  = UsageFault_Handler,
    [11] = SVC_Handler,
    [12] = DebugMon_Handler,
    [14] = PendSV_Handler,
    [15] = SysTick_Handler,
    [16 + 37] = USART1_IRQHandler,      /* IRQ 37 */
    [16 + 40] = EXTI15_10_IRQHandler,   /* IRQ 40 */
    /* unused entries are 0; they are never enabled in the NVIC */
};

void Reset_Handler(void)
{
    /* 1. Copy initialised globals (.data) from FLASH to RAM */
    uint32_t *src = &_sidata;
    for (uint32_t *dst = &_sdata; dst < &_edata; )
        *dst++ = *src++;

    /* 2. Zero uninitialised globals (.bss) - C standard requires this */
    for (uint32_t *dst = &_sbss; dst < &_ebss; )
        *dst++ = 0;

    /* 3. Run the application */
    main();

    /* main() should never return on a microcontroller */
    while (1) { }
}

void Default_Handler(void)
{
    /* Unexpected interrupt/fault: stop here so a debugger can show it */
    while (1) { }
}

/*
 * stm32f103.h - Minimal hand-written register map for STM32F103C8 (Blue Pill)
 *
 * Every address and bit position below comes from:
 *   RM0008 Reference Manual (STM32F101/102/103/105/107), ST Microelectronics
 *     - Memory map ............... Section 3.3, Table 3
 *     - RCC registers ............ Section 7.3
 *     - GPIO / AFIO registers .... Section 9.2 / 9.4
 *     - EXTI registers ........... Section 10.3
 *     - ADC registers ............ Section 11.12
 *     - USART registers .......... Section 27.6
 *   PM0056 Cortex-M3 Programming Manual (SysTick, NVIC)
 *
 * No CMSIS and no HAL: this file IS the whole hardware abstraction.
 */
#ifndef STM32F103_H
#define STM32F103_H

#include <stdint.h>

#define __IO volatile   /* volatile = compiler must really read/write the hardware every time */

/* ---------------- Peripheral register layouts (structs overlay the memory map) --------------- */

typedef struct {
    __IO uint32_t CR;        /* 0x00 Clock control                 */
    __IO uint32_t CFGR;      /* 0x04 Clock configuration           */
    __IO uint32_t CIR;       /* 0x08 Clock interrupt               */
    __IO uint32_t APB2RSTR;  /* 0x0C                               */
    __IO uint32_t APB1RSTR;  /* 0x10                               */
    __IO uint32_t AHBENR;    /* 0x14                               */
    __IO uint32_t APB2ENR;   /* 0x18 APB2 peripheral clock enable  */
    __IO uint32_t APB1ENR;   /* 0x1C APB1 peripheral clock enable  */
    __IO uint32_t BDCR;      /* 0x20                               */
    __IO uint32_t CSR;       /* 0x24                               */
} RCC_TypeDef;

typedef struct {
    __IO uint32_t CRL;   /* 0x00 config pins 0..7  (4 bits per pin) */
    __IO uint32_t CRH;   /* 0x04 config pins 8..15                  */
    __IO uint32_t IDR;   /* 0x08 input data                         */
    __IO uint32_t ODR;   /* 0x0C output data                        */
    __IO uint32_t BSRR;  /* 0x10 atomic bit set (low 16) / reset (high 16) */
    __IO uint32_t BRR;   /* 0x14 atomic bit reset                   */
    __IO uint32_t LCKR;  /* 0x18                                    */
} GPIO_TypeDef;

typedef struct {
    __IO uint32_t EVCR;       /* 0x00 */
    __IO uint32_t MAPR;       /* 0x04 */
    __IO uint32_t EXTICR[4];  /* 0x08..0x14 which port drives EXTI line x */
    __IO uint32_t MAPR2;      /* 0x1C */
} AFIO_TypeDef;

typedef struct {
    __IO uint32_t IMR;    /* interrupt mask           */
    __IO uint32_t EMR;    /* event mask               */
    __IO uint32_t RTSR;   /* rising-edge trigger      */
    __IO uint32_t FTSR;   /* falling-edge trigger     */
    __IO uint32_t SWIER;  /* software trigger         */
    __IO uint32_t PR;     /* pending (write 1 to clear) */
} EXTI_TypeDef;

typedef struct {
    __IO uint32_t SR;    /* 0x00 status  */
    __IO uint32_t DR;    /* 0x04 data    */
    __IO uint32_t BRR;   /* 0x08 baud    */
    __IO uint32_t CR1;   /* 0x0C control */
    __IO uint32_t CR2;   /* 0x10 */
    __IO uint32_t CR3;   /* 0x14 */
    __IO uint32_t GTPR;  /* 0x18 */
} USART_TypeDef;

typedef struct {
    __IO uint32_t SR;     /* 0x00 */
    __IO uint32_t CR1;    /* 0x04 */
    __IO uint32_t CR2;    /* 0x08 */
    __IO uint32_t SMPR1;  /* 0x0C sample time ch10..17 */
    __IO uint32_t SMPR2;  /* 0x10 sample time ch0..9   */
    __IO uint32_t JOFR[4];/* 0x14..0x20 */
    __IO uint32_t HTR;    /* 0x24 */
    __IO uint32_t LTR;    /* 0x28 */
    __IO uint32_t SQR1;   /* 0x2C */
    __IO uint32_t SQR2;   /* 0x30 */
    __IO uint32_t SQR3;   /* 0x34 1st conversion channel in bits 4:0 */
    __IO uint32_t JSQR;   /* 0x38 */
    __IO uint32_t JDR[4]; /* 0x3C..0x48 */
    __IO uint32_t DR;     /* 0x4C regular data */
} ADC_TypeDef;

typedef struct {
    __IO uint32_t ACR;    /* 0x00 access control (wait states) */
} FLASH_TypeDef;

typedef struct {
    __IO uint32_t CTRL;   /* 0xE000E010 */
    __IO uint32_t LOAD;   /* 0xE000E014 */
    __IO uint32_t VAL;    /* 0xE000E018 */
    __IO uint32_t CALIB;  /* 0xE000E01C */
} SysTick_TypeDef;

/* ---------------- Base addresses (RM0008 Table 3) ---------------- */
#define AFIO     ((AFIO_TypeDef   *) 0x40010000UL)
#define EXTI     ((EXTI_TypeDef   *) 0x40010400UL)
#define GPIOA    ((GPIO_TypeDef   *) 0x40010800UL)
#define GPIOB    ((GPIO_TypeDef   *) 0x40010C00UL)
#define GPIOC    ((GPIO_TypeDef   *) 0x40011000UL)
#define ADC1     ((ADC_TypeDef    *) 0x40012400UL)
#define USART1   ((USART_TypeDef  *) 0x40013800UL)
#define RCC      ((RCC_TypeDef    *) 0x40021000UL)
#define FLASH    ((FLASH_TypeDef  *) 0x40022000UL)
#define SYSTICK  ((SysTick_TypeDef*) 0xE000E010UL)
#define NVIC_ISER ((__IO uint32_t *) 0xE000E100UL)  /* ISER0..ISER2 */

/* ---------------- Bit definitions actually used ---------------- */
/* RCC_CR */
#define RCC_CR_HSION      (1UL << 0)
#define RCC_CR_HSIRDY     (1UL << 1)
#define RCC_CR_PLLON      (1UL << 24)
#define RCC_CR_PLLRDY     (1UL << 25)
/* RCC_CFGR */
#define RCC_CFGR_SW_PLL      (2UL << 0)
#define RCC_CFGR_SWS_Msk     (3UL << 2)
#define RCC_CFGR_SWS_PLL     (2UL << 2)
#define RCC_CFGR_PPRE1_DIV2  (4UL << 8)    /* APB1 max 36 MHz */
#define RCC_CFGR_ADCPRE_DIV6 (2UL << 14)   /* ADC clock max 14 MHz */
#define RCC_CFGR_PLLSRC_HSE  (1UL << 16)   /* 0 = HSI/2 */
#define RCC_CFGR_PLLMUL_Pos  18
/* RCC_APB2ENR */
#define RCC_APB2ENR_AFIOEN   (1UL << 0)
#define RCC_APB2ENR_IOPAEN   (1UL << 2)
#define RCC_APB2ENR_IOPBEN   (1UL << 3)
#define RCC_APB2ENR_IOPCEN   (1UL << 4)
#define RCC_APB2ENR_ADC1EN   (1UL << 9)
#define RCC_APB2ENR_USART1EN (1UL << 14)
/* FLASH_ACR */
#define FLASH_ACR_LATENCY_2  (2UL << 0)    /* 2 wait states for 48..72 MHz */
#define FLASH_ACR_PRFTBE     (1UL << 4)
/* USART */
#define USART_SR_RXNE   (1UL << 5)
#define USART_SR_TXE    (1UL << 7)
#define USART_CR1_RE    (1UL << 2)
#define USART_CR1_TE    (1UL << 3)
#define USART_CR1_RXNEIE (1UL << 5)
#define USART_CR1_UE    (1UL << 13)
/* ADC */
#define ADC_SR_EOC       (1UL << 1)
#define ADC_CR2_ADON     (1UL << 0)
#define ADC_CR2_CAL      (1UL << 2)
#define ADC_CR2_RSTCAL   (1UL << 3)
#define ADC_CR2_EXTSEL_SWSTART (7UL << 17)
#define ADC_CR2_EXTTRIG  (1UL << 20)
#define ADC_CR2_SWSTART  (1UL << 22)
/* SysTick */
#define SYSTICK_CTRL_ENABLE    (1UL << 0)
#define SYSTICK_CTRL_TICKINT   (1UL << 1)
#define SYSTICK_CTRL_CLKSOURCE (1UL << 2)  /* 1 = processor clock (HCLK) */

/* IRQ numbers (RM0008 Table 63, vector table) */
#define USART1_IRQn      37
#define EXTI15_10_IRQn   40

static inline void nvic_enable_irq(uint32_t irqn)
{
    NVIC_ISER[irqn >> 5] = 1UL << (irqn & 31U);
}

static inline void __enable_irq(void)  { __asm volatile ("cpsie i" ::: "memory"); }
static inline void __disable_irq(void) { __asm volatile ("cpsid i" ::: "memory"); }
static inline void __WFI(void)         { __asm volatile ("wfi"); }

#endif /* STM32F103_H */

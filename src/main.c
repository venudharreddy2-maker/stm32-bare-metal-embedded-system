/*
 * main.c - STM32F103C8 (Blue Pill) bare-metal demo for Wokwi
 *
 * Features (all done with direct register access, no HAL / no Arduino):
 *   1. RCC     : system clock 64 MHz from HSI/2 x 16 PLL (fallback 8 MHz HSI)
 *   2. SysTick : 1 ms interrupt -> millisecond time base (g_ms)
 *   3. GPIO    : PC13 on-board LED (heartbeat), PA5 external LED (blink)
 *   4. ADC1    : potentiometer on PA0 (channel 0) sets the PA5 blink period
 *   5. EXTI    : push button on PB12 (falling edge interrupt) pauses / resumes blinking
 *   6. USART1  : PA9 TX / PA10 RX, 115200 8N1, status printout + RX interrupt commands
 *
 * Pin map
 *   PA0  <- potentiometer wiper (analog)
 *   PA5  -> LED (+ 220R) to GND
 *   PA9  -> USART1_TX  -> Wokwi serial monitor
 *   PA10 <- USART1_RX  <- Wokwi serial monitor
 *   PB12 <- push button to GND (internal pull-up)
 *   PC13 -> on-board LED (active LOW)
 */
#include <stdint.h>
#include "stm32f103.h"

/* ------------------------------------------------------------------ */
/* Global state shared between ISRs and main loop -> must be volatile */
/* ------------------------------------------------------------------ */
static volatile uint32_t g_ms;              /* incremented by SysTick ISR every 1 ms */
static volatile uint8_t  g_paused;          /* toggled by button ISR                  */
static volatile uint32_t g_button_count;    /* number of accepted button presses      */
static volatile uint32_t g_last_press_ms;   /* for software debounce                  */
/* UART RX ring buffer: ISR writes at head, main loop reads at tail (no characters lost) */
#define RX_BUF_SIZE 32U                         /* power of 2 -> index wrap with & (size-1) */
static volatile char     g_rx_buf[RX_BUF_SIZE];
static volatile uint32_t g_rx_head, g_rx_tail;

static uint32_t SystemCoreClock = 8000000UL;   /* updated by clock_init() */

#define TIMEOUT 100000UL   /* loop guard so we never hang if a flag never sets */

/* ============================ CLOCK ============================== */
static void clock_init(void)
{
    /* HSI (8 MHz RC) is already running after reset. Use PLL = HSI/2 * 16 = 64 MHz.
     * (HSE crystal + PLL x9 = 72 MHz is the "real board" option; HSI is used here
     *  because it needs no external crystal, so it is the safest choice in simulation.) */

    /* Flash needs 2 wait states above 48 MHz, else the CPU reads wrong instructions */
    FLASH->ACR = FLASH_ACR_PRFTBE | FLASH_ACR_LATENCY_2;

    /* Buses: AHB = /1 (64 MHz), APB1 = /2 (32 MHz, max 36), APB2 = /1 (64 MHz),
     *        ADC  = APB2/6 = 10.67 MHz (max 14 MHz) */
    RCC->CFGR = RCC_CFGR_PPRE1_DIV2 | RCC_CFGR_ADCPRE_DIV6
              | (14UL << RCC_CFGR_PLLMUL_Pos);   /* PLLMUL field 1110b = x16, PLLSRC = 0 (HSI/2) */

    RCC->CR |= RCC_CR_PLLON;
    uint32_t t = TIMEOUT;
    while (!(RCC->CR & RCC_CR_PLLRDY) && --t) { }
    if (t == 0) {               /* PLL failed to lock: stay on HSI 8 MHz */
        FLASH->ACR = FLASH_ACR_PRFTBE;
        RCC->CFGR = 0;          /* all buses /1, ADC = 8 MHz / 2 = 4 MHz */
        SystemCoreClock = 8000000UL;
        return;
    }

    RCC->CFGR |= RCC_CFGR_SW_PLL;              /* switch system clock to PLL */
    t = TIMEOUT;
    while (((RCC->CFGR & RCC_CFGR_SWS_Msk) != RCC_CFGR_SWS_PLL) && --t) { }

    SystemCoreClock = 64000000UL;
}

static uint32_t apb2_clock(void) { return SystemCoreClock; }   /* PPRE2 = /1, USART1 + ADC live on APB2 */

/* ============================ SYSTICK ============================ */
static void systick_init(void)
{
    /* SysTick is a 24-bit down counter. Reload = (clock / 1000) - 1 -> interrupt every 1 ms */
    SYSTICK->LOAD = (SystemCoreClock / 1000UL) - 1UL;
    SYSTICK->VAL  = 0;
    SYSTICK->CTRL = SYSTICK_CTRL_CLKSOURCE | SYSTICK_CTRL_TICKINT | SYSTICK_CTRL_ENABLE;
}

void SysTick_Handler(void)
{
    g_ms++;
}

static uint32_t millis(void) { return g_ms; }   /* 32-bit read is atomic on Cortex-M3 */

/* ============================ GPIO =============================== */
/* Each pin uses 4 bits in CRL (pins 0-7) or CRH (pins 8-15): [CNF1 CNF0 MODE1 MODE0]
 *   0x0 = analog input
 *   0x2 = general purpose output push-pull, 2 MHz
 *   0x4 = floating input
 *   0x8 = input with pull-up / pull-down (ODR bit chooses: 1 = up)
 *   0xB = alternate function push-pull, 50 MHz        */
static void gpio_config(GPIO_TypeDef *port, uint32_t pin, uint32_t mode)
{
    volatile uint32_t *cr = (pin < 8) ? &port->CRL : &port->CRH;
    uint32_t shift = (pin & 7U) * 4U;
    *cr = (*cr & ~(0xFUL << shift)) | (mode << shift);
}

#define PIN_SET(port, pin)   ((port)->BSRR = (1UL << (pin)))          /* atomic, no read-modify-write */
#define PIN_RESET(port, pin) ((port)->BSRR = (1UL << ((pin) + 16U)))
#define PIN_TOGGLE(port, pin) ((port)->ODR ^= (1UL << (pin)))

static void gpio_init(void)
{
    /* Clocks OFF by default to save power -> must enable before touching registers */
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN | RCC_APB2ENR_IOPCEN | RCC_APB2ENR_AFIOEN;

    gpio_config(GPIOA, 0,  0x0);   /* PA0  analog (pot)          */
    gpio_config(GPIOA, 5,  0x2);   /* PA5  output (LED)          */
    gpio_config(GPIOA, 9,  0xB);   /* PA9  AF push-pull (TX)     */
    gpio_config(GPIOA, 10, 0x4);   /* PA10 floating input (RX)   */
    gpio_config(GPIOB, 12, 0x8);   /* PB12 input with pull...    */
    PIN_SET(GPIOB, 12);            /*      ...UP                 */
    gpio_config(GPIOC, 13, 0x2);   /* PC13 output (on-board LED) */
    PIN_SET(GPIOC, 13);            /* active low -> start OFF    */
}

/* ============================ USART1 ============================= */
static void uart_init(uint32_t baud)
{
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN;
    /* BRR = f_PCLK / baud (mantissa.fraction in 1/16 units), rounded */
    USART1->BRR = (apb2_clock() + baud / 2U) / baud;     /* 64 MHz / 115200 = 555.6 -> 556 */
    USART1->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE | USART_CR1_UE;
    nvic_enable_irq(USART1_IRQn);
}

static void uart_putc(char c)
{
    while (!(USART1->SR & USART_SR_TXE)) { }   /* wait until TX data register empty */
    USART1->DR = (uint8_t)c;
}

static void uart_puts(const char *s)
{
    while (*s) {
        if (*s == '\n') uart_putc('\r');
        uart_putc(*s++);
    }
}

static void uart_putu(uint32_t v)
{
    char buf[11];
    int i = 0;
    do { buf[i++] = (char)('0' + v % 10U); v /= 10U; } while (v);
    while (i) uart_putc(buf[--i]);
}

void USART1_IRQHandler(void)
{
    if (USART1->SR & USART_SR_RXNE) {      /* reading DR also clears RXNE */
        char c = (char)USART1->DR;
        uint32_t next = (g_rx_head + 1U) & (RX_BUF_SIZE - 1U);
        if (next != g_rx_tail) {           /* drop the character if the buffer is full */
            g_rx_buf[g_rx_head] = c;
            g_rx_head = next;
        }
    }
}

/* ============================ ADC1 =============================== */
static void adc_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;

    ADC1->SMPR2 = 7UL << 0;          /* channel 0 sample time = 239.5 cycles (slow, accurate) */
    ADC1->SQR1  = 0;                 /* 1 conversion in the regular sequence */
    ADC1->SQR3  = 0;                 /* 1st conversion = channel 0 (PA0) */
    ADC1->CR2   = ADC_CR2_EXTSEL_SWSTART | ADC_CR2_EXTTRIG | ADC_CR2_ADON;   /* power on */

    for (volatile int d = 0; d < 1000; d++) { }   /* t_STAB: ADC needs ~1 us to wake up */

    /* Self-calibration (RM0008 11.4) - guarded by timeout */
    uint32_t t = TIMEOUT;
    ADC1->CR2 |= ADC_CR2_RSTCAL;
    while ((ADC1->CR2 & ADC_CR2_RSTCAL) && --t) { }
    t = TIMEOUT;
    ADC1->CR2 |= ADC_CR2_CAL;
    while ((ADC1->CR2 & ADC_CR2_CAL) && --t) { }
}

static uint16_t adc_read(void)
{
    ADC1->CR2 |= ADC_CR2_SWSTART;                 /* start one conversion */
    uint32_t t = TIMEOUT;
    while (!(ADC1->SR & ADC_SR_EOC) && --t) { }   /* wait End Of Conversion */
    return (uint16_t)(ADC1->DR & 0x0FFFU);        /* 12-bit result, reading DR clears EOC */
}

/* ============================ EXTI =============================== */
static void button_exti_init(void)
{
    /* Route PB12 to EXTI line 12: EXTICR4 (index 3) bits 3:0, value 0001b = port B */
    AFIO->EXTICR[3] = (AFIO->EXTICR[3] & ~0xFUL) | 0x1UL;

    EXTI->FTSR |= 1UL << 12;   /* falling edge = button pressed (pull-up -> GND) */
    EXTI->RTSR &= ~(1UL << 12);
    EXTI->PR    = 1UL << 12;   /* clear any stale pending flag */
    EXTI->IMR  |= 1UL << 12;   /* unmask line 12 */

    nvic_enable_irq(EXTI15_10_IRQn);   /* lines 10..15 share one NVIC vector */
}

void EXTI15_10_IRQHandler(void)
{
    if (EXTI->PR & (1UL << 12)) {
        EXTI->PR = 1UL << 12;          /* write 1 to clear, otherwise ISR re-enters forever */

        uint32_t now = g_ms;
        if (now - g_last_press_ms > 200U) {   /* 200 ms software debounce */
            g_last_press_ms = now;
            g_paused ^= 1U;
            g_button_count++;
        }
    }
}

/* ============================ APP ================================ */
static void print_help(void)
{
    uart_puts("\nCommands:  h = help   s = status   p = pause/resume\n");
}

static void print_status(uint16_t adc, uint32_t period)
{
    uart_puts("t=");       uart_putu(millis());
    uart_puts(" ms  ADC="); uart_putu(adc);
    uart_puts("  period="); uart_putu(period);
    uart_puts(" ms  presses="); uart_putu(g_button_count);
    uart_puts(g_paused ? "  [PAUSED]\n" : "  [RUNNING]\n");
}

int main(void)
{
    clock_init();
    systick_init();
    gpio_init();
    uart_init(115200);
    adc_init();
    button_exti_init();
    __enable_irq();

    uart_puts("\n=== STM32F103 bare-metal demo (Wokwi) ===\nSYSCLK = ");
    uart_putu(SystemCoreClock / 1000000UL);
    uart_puts(" MHz\n");
    print_help();

    uint32_t t_blink = 0, t_heart = 0, t_report = 0;
    uint16_t adc = 0;
    uint32_t period = 500;

    while (1) {
        uint32_t now = millis();

        /* Read pot and map 0..4095 -> 50..1000 ms blink period */
        adc    = adc_read();
        period = 50U + ((uint32_t)adc * 950U) / 4095U;

        /* External LED blink (non-blocking timing: compare timestamps, never delay) */
        if (!g_paused && (now - t_blink >= period)) {
            t_blink = now;
            PIN_TOGGLE(GPIOA, 5);
        }
        if (g_paused) PIN_RESET(GPIOA, 5);

        /* On-board LED heartbeat: shows the CPU is alive */
        if (now - t_heart >= 500U) {
            t_heart = now;
            PIN_TOGGLE(GPIOC, 13);
        }

        /* Periodic status report */
        if (now - t_report >= 1000U) {
            t_report = now;
            print_status(adc, period);
        }

        /* Handle every character the RX interrupt has buffered */
        while (g_rx_tail != g_rx_head) {
            char c = g_rx_buf[g_rx_tail];
            g_rx_tail = (g_rx_tail + 1U) & (RX_BUF_SIZE - 1U);
            if (c == '\r' || c == '\n') continue;          /* ignore Enter */
            uart_puts("> "); uart_putc(c); uart_putc('\r'); uart_putc('\n');   /* echo what was typed */
            switch (c) {
            case 'h': case 'H': print_help(); break;
            case 's': case 'S': print_status(adc, period); break;
            case 'p': case 'P': g_paused ^= 1U; uart_puts(g_paused ? "Paused\n" : "Resumed\n"); break;
            default: uart_puts("Unknown command, type h\n"); break;
            }
        }
    }
}

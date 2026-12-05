/*
 * wokwi.com (browser) version - register-level code inside an Arduino sketch.
 *
 * Why this file exists: on wokwi.com the Blue Pill is compiled with the STM32 Arduino
 * core, which owns main(), the vector table and the SysTick/EXTI/TIM interrupt handlers.
 * So here we use NO Arduino functions (no pinMode/digitalWrite/Serial/delay), only
 * registers, and we POLL flags instead of writing our own ISRs.
 * The core has already set the clock to 72 MHz (APB2 = 72 MHz, APB1 = 36 MHz).
 *
 * Use the same diagram.json as the VS Code project.
 * For the full interrupt-driven bare-metal version see the root folder (VS Code + Wokwi).
 */

/* GPIO 4-bit config helper (CNF1 CNF0 MODE1 MODE0) */
static void gpio_config(GPIO_TypeDef *port, uint32_t pin, uint32_t mode)
{
  volatile uint32_t *cr = (pin < 8) ? &port->CRL : &port->CRH;
  uint32_t shift = (pin & 7U) * 4U;
  *cr = (*cr & ~(0xFUL << shift)) | (mode << shift);
}

static void uart_putc(char c) { while (!(USART1->SR & (1UL << 7))) {} USART1->DR = (uint8_t)c; }
static void uart_puts(const char *s) { while (*s) { if (*s == '\n') uart_putc('\r'); uart_putc(*s++); } }
static void uart_putu(uint32_t v) { char b[11]; int i = 0; do { b[i++] = '0' + v % 10; v /= 10; } while (v); while (i) uart_putc(b[--i]); }

static uint16_t adc_read(void)
{
  ADC1->CR2 |= (1UL << 22);                       /* SWSTART: start conversion */
  uint32_t t = 100000; while (!(ADC1->SR & (1UL << 1)) && --t) {}   /* wait EOC */
  return ADC1->DR & 0x0FFF;
}

static volatile uint32_t ms;   /* our own 1 ms counter driven by TIM3 (polled) */

void setup()
{
  /* Clocks: GPIOA, GPIOB, GPIOC, AFIO, ADC1, USART1 on APB2; TIM3 on APB1 */
  RCC->APB2ENR |= (1UL<<0)|(1UL<<2)|(1UL<<3)|(1UL<<4)|(1UL<<9)|(1UL<<14);
  RCC->APB1ENR |= (1UL<<1);

  gpio_config(GPIOA, 0, 0x0);                     /* PA0 analog        */
  gpio_config(GPIOA, 5, 0x2);                     /* PA5 output        */
  gpio_config(GPIOA, 9, 0xB);                     /* PA9 AF push-pull  */
  gpio_config(GPIOA, 10, 0x4);                    /* PA10 input        */
  gpio_config(GPIOB, 12, 0x8); GPIOB->BSRR = 1UL << 12;   /* PB12 pull-up */
  gpio_config(GPIOC, 13, 0x2); GPIOC->BSRR = 1UL << 13;   /* PC13 LED off */

  USART1->BRR = (SystemCoreClock + 57600) / 115200;       /* APB2 = SYSCLK */
  USART1->CR1 = (1UL<<13) | (1UL<<3) | (1UL<<2);           /* UE TE RE */

  ADC1->SMPR2 = 7; ADC1->SQR1 = 0; ADC1->SQR3 = 0;
  ADC1->CR2 = (7UL<<17) | (1UL<<20) | 1UL;                 /* SWSTART trigger, ADON */

  /* TIM3: timer clock = 72 MHz (APB1 x2). PSC -> 1 MHz, ARR -> 1 ms update */
  TIM3->PSC = (SystemCoreClock / 1000000UL) - 1;
  TIM3->ARR = 1000 - 1;
  TIM3->EGR = 1; TIM3->SR = 0; TIM3->CR1 = 1;

  uart_puts("\n=== STM32F103 register-level demo (wokwi.com) ===\n");
}

void loop()
{
  static uint32_t t_blink, t_heart, t_report, last_press;
  static uint8_t paused, prev_btn = 1;
  static uint32_t presses;

  if (TIM3->SR & 1) { TIM3->SR = 0; ms++; }        /* poll update flag = 1 ms tick */

  uint16_t adc = adc_read();
  uint32_t period = 50 + (uint32_t)adc * 950 / 4095;

  uint8_t btn = (GPIOB->IDR >> 12) & 1;             /* edge detect + debounce */
  if (prev_btn && !btn && ms - last_press > 200) { last_press = ms; paused ^= 1; presses++; }
  prev_btn = btn;

  if (!paused && ms - t_blink >= period) { t_blink = ms; GPIOA->ODR ^= 1UL << 5; }
  if (paused) GPIOA->BSRR = 1UL << (5 + 16);
  if (ms - t_heart >= 500) { t_heart = ms; GPIOC->ODR ^= 1UL << 13; }
  if (ms - t_report >= 1000) {
    t_report = ms;
    uart_puts("t="); uart_putu(ms); uart_puts(" ms  ADC="); uart_putu(adc);
    uart_puts("  period="); uart_putu(period); uart_puts(" ms  presses="); uart_putu(presses);
    uart_puts(paused ? "  [PAUSED]\n" : "  [RUNNING]\n");
  }
}

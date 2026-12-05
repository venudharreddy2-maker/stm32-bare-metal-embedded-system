# STM32 Bare-Metal Embedded System

Register-level firmware for the **STM32F103C8** (ARM Cortex-M3, Blue Pill board), with **no HAL, no CMSIS drivers and no Arduino functions**. Every peripheral is configured by writing its registers directly, using ST's reference manual **RM0008**.

**▶ Run it in your browser:** https://wokwi.com/projects/482567221425864705

![Simulation in Wokwi](docs/simulation.png)

## What it does

| Input / output | Pin | Peripheral | Behaviour |
|---|---|---|---|
| Potentiometer | PA0 | ADC1 (12-bit) | Sets the red LED's blink period, 50–1000 ms |
| Push button | PB12 | GPIO input, pull-up | Pauses / resumes blinking (debounced) |
| Red LED | PA5 | GPIO output | Blinks at the potentiometer-controlled rate |
| On-board LED | PC13 | GPIO output | 500 ms heartbeat |
| Serial monitor | PA9 / PA10 | USART1, 115200 8N1 | Status line every second |

Example output:

```
t=9000 ms   ADC=1473  period=391 ms  presses=0  [RUNNING]
t=10000 ms  ADC=2033  period=521 ms  presses=0  [RUNNING]
```

## Two versions

| | `wokwi-web/` (browser) | Root folder (full bare-metal) |
|---|---|---|
| Runs in | wokwi.com | VS Code + Wokwi extension |
| Startup code / vector table | Arduino core's | **Own** (`src/startup.c`) |
| Linker script | Arduino core's | **Own** (`linker/stm32f103c8.ld`) |
| Register definitions | ST's CMSIS header | **Own** (`src/stm32f103.h`) |
| System clock | 72 MHz (set by core) | 64 MHz (own RCC/PLL setup) |
| Timing | TIM3 overflow flag, polled | SysTick **interrupt** |
| Button | Polled, edge detect | EXTI **interrupt** |

## How every peripheral is programmed

The same three steps, every time:

1. **Enable its clock** in `RCC->APB2ENR` / `APB1ENR` (peripherals are off at reset to save power).
2. **Configure it** through its control registers (e.g. GPIO mode bits in `CRL`/`CRH`, `USART1->BRR`).
3. **Use it** through its data and status registers (`GPIOA->ODR`, `ADC1->DR`, `USART1->SR`).

## Design decisions

- **Non-blocking timing:** the main loop compares timestamps (`now - last >= period`) instead of calling `delay()`, so input is never missed.
- **Debouncing:** only a 1→0 edge counts, and presses within 200 ms are ignored.
- **Atomic pin writes:** `BSRR` sets or clears a pin in one write (no read-modify-write).
- **Overflow-safe time compare:** unsigned subtraction keeps working when the 32-bit ms counter wraps.
- **Timeouts on every wait loop,** so a missing hardware flag can never hang the system.

## Verification status (full bare-metal version, Wokwi for VS Code)

| Feature | Result |
|---|---|
| Own startup code, vector table, linker script | ✅ boots, prints banner |
| Clock tree: HSI/2 × 16 PLL = 64 MHz | ✅ `SYSCLK = 64 MHz` |
| SysTick 1 ms interrupt | ✅ status exactly every 1000 ms |
| USART1 transmit, 115200 baud | ✅ |
| ADC1 potentiometer | ✅ readings follow the knob |
| EXTI interrupt on PB12 button | ✅ press count and pause/resume |

Paused simulation: Wokwi labels every pin with the mode the firmware configured (PB12 `IN Pull-up`, PA9 `UART1 TX`, PA5 and PC13 `OUT`):

![Full bare-metal version running in Wokwi for VS Code](docs/vscode-baremetal.png)

## Test results (Wokwi)

Period = 50 + ADC × 950 / 4095

| Knob position | ADC | Expected period | Measured period |
|---|---|---|---|
| Slightly turned | 212 | 99 ms | 99 ms |
| About one third | 1473 | 391 ms | 391 ms |
| Middle | 2033 (theory: 2047 at 1.65 V) | 521 ms | 521 ms |

## Repository layout

```
wokwi-web/sketch.ino      browser version (paste into a Wokwi Blue Pill project)
wokwi-web/diagram.json    circuit for the browser version
src/stm32f103.h           hand-written register map (addresses from RM0008)
src/startup.c             vector table + Reset_Handler (.data copy, .bss clear)
src/main.c                drivers (RCC, SysTick, GPIO, USART, ADC, EXTI) + application
linker/stm32f103c8.ld     64 KB flash @ 0x08000000, 20 KB RAM @ 0x20000000
Makefile / build.bat      build with arm-none-eabi-gcc (Linux/macOS / Windows)
diagram.json, wokwi.toml  Wokwi for VS Code configuration
build/firmware.elf        prebuilt firmware, so the simulation runs without a compiler
```

## Run it

**Browser:** open the Wokwi link above and press ▶. Turn the knob (click it, then use the arrow keys) and press the button.

**VS Code (full bare-metal):**

1. Install VS Code and the **Wokwi Simulator** extension; `F1 → Wokwi: Request a New License`.
2. Open this folder and run `F1 → Wokwi: Start Simulator` (uses the prebuilt `build/firmware.elf`).
3. To rebuild: install the Arm GNU Toolchain, then `make` (or `build.bat` on Windows).

## What I learned

- Reading a microcontroller reference manual to find register addresses and bit fields
- The Cortex-M boot sequence: vector table, reset handler, `.data`/`.bss` initialisation
- Clock tree constraints (APB1 ≤ 36 MHz, ADC clock ≤ 14 MHz, flash wait states)
- Polling vs interrupts, NVIC configuration, and why shared variables must be `volatile`
- UART baud-rate calculation and ADC conversion sequence

## Next steps

- Verify the UART command interface (`h`/`s`/`p`, RX interrupt + ring buffer, already in `src/main.c`)
- PWM (TIM2) to dim the LED from the potentiometer
- DMA for continuous ADC sampling
- I2C OLED display driver
- Run on a real Blue Pill board

## References

- ST RM0008 — STM32F101/102/103/105/107 Reference Manual
- ST PM0056 — Cortex-M3 Programming Manual
- Wokwi documentation — https://docs.wokwi.com

## License

MIT

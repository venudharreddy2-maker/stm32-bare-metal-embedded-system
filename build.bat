@echo off
REM Windows build script (no "make" needed). Run from the project folder:  .\build.bat
set CFLAGS=-mcpu=cortex-m3 -mthumb -std=c11 -Og -g3 -Wall -Wextra -ffreestanding -ffunction-sections -fdata-sections -Isrc
set LDFLAGS=-mcpu=cortex-m3 -mthumb -Tlinker/stm32f103c8.ld -nostartfiles --specs=nano.specs --specs=nosys.specs -Wl,--gc-sections -Wl,-Map=build/firmware.map

where arm-none-eabi-gcc >nul 2>nul || (echo ERROR: arm-none-eabi-gcc not found on PATH & exit /b 1)
if not exist build mkdir build

arm-none-eabi-gcc %CFLAGS% -c src/startup.c -o build/startup.o || goto :err
arm-none-eabi-gcc %CFLAGS% -c src/main.c    -o build/main.o    || goto :err
arm-none-eabi-gcc build/startup.o build/main.o %LDFLAGS% -o build/firmware.elf || goto :err
arm-none-eabi-objcopy -O ihex   build/firmware.elf build/firmware.hex || goto :err
arm-none-eabi-objcopy -O binary build/firmware.elf build/firmware.bin || goto :err
arm-none-eabi-size build/firmware.elf
echo.
echo BUILD OK  -^>  build\firmware.elf  (now F1 -^> Wokwi: Start Simulator)
exit /b 0

:err
echo.
echo BUILD FAILED
exit /b 1

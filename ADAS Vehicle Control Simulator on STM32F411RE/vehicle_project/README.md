# Vehicle Control System - STM32F411RE (CMSIS bare-metal)

## Software Structure
```
Core/Src/main.c        board bring-up only (no registers, no logic)

App/                   Application layer: vehicle logic, never touches a register
  Inc/app_config.h     all tunables
  Src/app.c            wires driver callbacks to application modules, starts 100ms tick
  Src/app_vehicle.c    gears / engine / ADAS (D forward, R rear) / speed / battery / UART 'R' reset
  Src/app_telemetry.c  UART text frame

Drivers/               Driver layer: registers, ISRs, DMA; knows nothing about the vehicle
  Inc/drv_device.h     only place that includes stm32f4xx.h
  Inc/drv_irq_priority.h, drv_critical.h
  drv_system  drv_gpio  drv_button (EXTI + TIM4 debounce)  drv_adc (ADC+DMA)
  drv_timer (TIM3 100ms)  drv_uart (TX DMA, RX interrupt)

PC_Tool/car_twin.py    3D digital twin (Ursina + pyserial), not part of the STM32 build
```

## Layer rules
1. App includes only drv_*.h public APIs (no stm32f4xx.h, no registers).
2. Drivers never include App headers; events go up through callbacks.
3. Hardware values (pins, priorities, baud) live in Drivers; behaviour values live in app_config.h.

## Adding to STM32CubeIDE
1. Copy `App` and `Drivers` into the project (rename `Drivers` to `Drv` if CubeMX already has a Drivers folder).
2. Properties > C/C++ General > Paths and Symbols:
   - Source Location: add App and Drivers
   - Includes (GNU C): add App/Inc and Drivers/Inc
3. Replace Core/Src/main.c with the one here.
4. Remove duplicate handlers (TIM3, EXTI*, USART2, DMA1_Stream6) from stm32f4xx_it.c if present.

## Features
- ADAS auto-brake in D (obstacle ahead) and R (obstacle behind); R threshold: APP_SAFE_DISTANCE_REVERSE_THRESHOLD_UNITS
- Send 'R' over UART (115200) to reset battery to 100%

## 3D tool
```
pip install ursina pyserial
python PC_Tool/car_twin.py --port COM5
python PC_Tool/car_twin.py --demo      # G toggles D/R, R resets battery, C switches camera
```

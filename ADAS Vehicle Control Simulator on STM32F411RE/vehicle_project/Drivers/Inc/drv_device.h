/**
 * drv_device.h - the ONLY place the CMSIS device header is pulled in.
 * Driver .c files include this; Application files must never include it.
 */
#ifndef DRV_DEVICE_H
#define DRV_DEVICE_H

#ifndef STM32F411xE
#define STM32F411xE
#endif
#include "stm32f4xx.h"

#endif /* DRV_DEVICE_H */

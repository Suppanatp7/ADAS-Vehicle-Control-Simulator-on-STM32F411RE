#ifndef DRV_CRITICAL_H
#define DRV_CRITICAL_H

#include <stdint.h>
#include "drv_device.h"

/**
 * drv_critical.h - nestable critical section (saves/restores PRIMASK).
 * Safe to call from both thread and ISR context.
 */


static inline uint32_t Drv_Critical_Enter(void)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    return primask;
}

static inline void Drv_Critical_Exit(uint32_t primask)
{
    if (primask == 0U)
    {
        __enable_irq();
    }
}

#endif /* DRV_CRITICAL_H */

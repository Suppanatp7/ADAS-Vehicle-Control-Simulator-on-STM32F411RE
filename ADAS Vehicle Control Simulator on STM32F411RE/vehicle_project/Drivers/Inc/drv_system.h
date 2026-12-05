#ifndef DRV_SYSTEM_H
#define DRV_SYSTEM_H

/** HSI -> PLL -> SYSCLK 84MHz, flash latency, NVIC priority grouping. */
void Drv_System_Init(void);

/** Sleep until the next interrupt. */
void Drv_System_WaitForInterrupt(void);

#endif /* DRV_SYSTEM_H */

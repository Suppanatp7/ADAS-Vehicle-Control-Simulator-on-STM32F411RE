#ifndef DRV_TIMER_H
#define DRV_TIMER_H

/**
 * drv_timer.h - TIM3 periodic tick (100ms).
 */

typedef void (*drv_timer_cb_t)(void);

void Drv_Timer_Init(void);
void Drv_Timer_SetCallback(drv_timer_cb_t cb);
void Drv_Timer_Start(void);

#endif /* DRV_TIMER_H */

#ifndef DRV_BUTTON_H
#define DRV_BUTTON_H

#include <stdint.h>
#include "drv_gpio.h"

/**
 * drv_button.h - interrupt-driven buttons (EXTI) with interrupt-driven
 * debounce (TIM4 2ms tick). No polling.
 *
 * Callback argument:
 *   - SHIFT_UP / SHIFT_DOWN / ENGINE : falling edge only, pressed is always 1
 *   - BRAKE                          : both edges, pressed = current level
 */


typedef void (*drv_button_cb_t)(uint8_t pressed);

void Drv_Button_Init(void);
void Drv_Button_SetCallback(drv_button_id_t id, drv_button_cb_t cb);

#endif /* DRV_BUTTON_H */

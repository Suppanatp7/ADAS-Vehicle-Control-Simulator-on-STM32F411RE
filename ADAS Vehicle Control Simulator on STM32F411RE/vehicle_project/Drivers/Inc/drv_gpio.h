#ifndef DRV_GPIO_H
#define DRV_GPIO_H

#include <stdint.h>

/**
 * drv_gpio.h - ALL pin muxing/config lives here, plus LED and button-level APIs.
 */


typedef enum
{
    DRV_LED_GEAR0 = 0,   /* PA5 - gear code bit 0 */
    DRV_LED_GEAR1,       /* PA6 - gear code bit 1 */
    DRV_LED_ENGINE,      /* PA7 */
    DRV_LED_BRAKE,       /* PB6 */
    DRV_LED_COUNT
} drv_led_t;

typedef enum
{
    DRV_BTN_SHIFT_UP = 0,  /* PA10 */
    DRV_BTN_SHIFT_DOWN,    /* PB3  */
    DRV_BTN_ENGINE,        /* PB5  */
    DRV_BTN_BRAKE,         /* PB4  */
    DRV_BTN_COUNT
} drv_button_id_t;

void    Drv_Gpio_Init(void);
void    Drv_Led_Write(drv_led_t led, uint8_t on);
void    Drv_Led_Toggle(drv_led_t led);
uint8_t Drv_Gpio_IsButtonPressed(drv_button_id_t id);   /* active-LOW wiring: 1 = pressed */

#endif /* DRV_GPIO_H */

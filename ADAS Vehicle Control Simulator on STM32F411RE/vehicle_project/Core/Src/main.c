/**
 * main.c - board bring-up only. No register access, no application logic.
 */
#include "drv_system.h"
#include "drv_gpio.h"
#include "drv_button.h"
#include "drv_adc.h"
#include "drv_uart.h"
#include "drv_timer.h"
#include "app.h"

int main(void)
{
    Drv_System_Init();
    Drv_Gpio_Init();      /* pins first: every other driver relies on them */
    Drv_Button_Init();
    Drv_Adc_Init();
    Drv_Uart_Init();
    Drv_Timer_Init();

    App_Init();           /* registers callbacks and starts the 100ms tick */

    for (;;)
    {
        Drv_System_WaitForInterrupt();
    }
}

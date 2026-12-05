#include "app.h"
#include "app_vehicle.h"
#include "app_telemetry.h"
#include "drv_button.h"
#include "drv_timer.h"
#include "drv_uart.h"

/* 100ms control tick (runs in TIM3 interrupt context) */
static void App_OnTick(void)
{
    AppVehicle_Step100ms();
    AppTelemetry_Tick100ms();
}

void App_Init(void)
{
    AppVehicle_Init();
    AppTelemetry_Init();

    Drv_Button_SetCallback(DRV_BTN_SHIFT_UP,   AppVehicle_OnShiftUp);
    Drv_Button_SetCallback(DRV_BTN_SHIFT_DOWN, AppVehicle_OnShiftDown);
    Drv_Button_SetCallback(DRV_BTN_ENGINE,     AppVehicle_OnEngineToggle);
    Drv_Button_SetCallback(DRV_BTN_BRAKE,      AppVehicle_OnBrake);

    Drv_Uart_SetRxCallback(AppVehicle_OnRxByte);

    Drv_Timer_SetCallback(App_OnTick);
    Drv_Timer_Start();                      /* start last: everything is wired */
}

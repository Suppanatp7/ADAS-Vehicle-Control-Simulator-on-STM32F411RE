#ifndef APP_VEHICLE_H
#define APP_VEHICLE_H

#include <stdint.h>

/**
 * app_vehicle.h - vehicle logic: gear/engine interlocks, ADAS, speed ramp,
 * battery model. Talks to hardware ONLY through Drv_* APIs.
 */


typedef enum
{
    APP_GEAR_P = 0,   /* gear LEDs 00 */
    APP_GEAR_R = 1,   /* 01 */
    APP_GEAR_N = 2,   /* 10 */
    APP_GEAR_D = 3    /* 11 */
} app_gear_t;

typedef struct
{
    uint8_t    engine_on;
    app_gear_t gear;
    uint16_t   speed_kmh;
    uint16_t   distance_units;
    uint8_t    adas_braking;
    uint8_t    brake_held;
    uint16_t   battery_permille;
    uint8_t    battery_low;
    uint8_t    battery_critical;
} app_vehicle_status_t;

void AppVehicle_Init(void);
void AppVehicle_Step100ms(void);

/* Input events (registered by app.c as driver callbacks) */
void AppVehicle_OnShiftUp(uint8_t pressed);
void AppVehicle_OnShiftDown(uint8_t pressed);
void AppVehicle_OnEngineToggle(uint8_t pressed);
void AppVehicle_OnBrake(uint8_t pressed);
void AppVehicle_OnRxByte(uint8_t byte);

/* Read-only views for other application modules */
void    AppVehicle_GetStatus(app_vehicle_status_t *out);
/** Copies the pending diagnostic text to out and clears it. Returns 1 if there was one. */
uint8_t AppVehicle_TakeRejectMsg(char *out, uint16_t out_len);

#endif /* APP_VEHICLE_H */

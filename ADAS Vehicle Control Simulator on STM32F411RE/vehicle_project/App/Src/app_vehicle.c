#include "app_vehicle.h"
#include "app_config.h"
#include "drv_adc.h"
#include "drv_gpio.h"
#include "drv_critical.h"

/* ---- State shared between EXTI / UART ISRs and the TIM3 tick -> volatile ---- */
static volatile app_gear_t s_gear               = APP_GEAR_P;
static volatile uint8_t    s_engine_on          = 0U;
static volatile uint16_t   s_speed_kmh          = 0U;
static volatile uint8_t    s_adas_braking       = 0U;
static volatile uint8_t    s_brake_held         = 0U;
static volatile uint16_t   s_battery_permille   = APP_BATTERY_START_PERMILLE;
static volatile uint8_t    s_battery_low        = 0U;
static volatile uint8_t    s_battery_critical   = 0U;
static volatile uint32_t   s_batt_drain_accum   = 0U;
static volatile uint8_t    s_gear_flash_ticks   = 0U;
static volatile uint8_t    s_engine_flash_ticks = 0U;
static volatile char       s_reject_msg[APP_REJECT_MSG_LEN];

static uint16_t            s_distance_units     = 100U;   /* touched only from the tick */

/* ---------------------------------------------------------------------------
 * Reject-message mailbox (written from several ISR priorities -> critical section)
 * ------------------------------------------------------------------------- */
static void SetRejectMsg(const char *msg)
{
    uint16_t i = 0U;
    uint32_t primask = Drv_Critical_Enter();

    while ((msg[i] != '\0') && (i < (APP_REJECT_MSG_LEN - 1U)))
    {
        s_reject_msg[i] = msg[i];
        i++;
    }
    s_reject_msg[i] = '\0';

    Drv_Critical_Exit(primask);
}

uint8_t AppVehicle_TakeRejectMsg(char *out, uint16_t out_len)
{
    uint8_t  have = 0U;
    uint16_t i    = 0U;
    uint32_t primask;

    if ((out == 0) || (out_len == 0U)) { return 0U; }

    primask = Drv_Critical_Enter();
    if (s_reject_msg[0] != '\0')
    {
        while ((s_reject_msg[i] != '\0') && (i < (out_len - 1U)))
        {
            out[i] = s_reject_msg[i];
            i++;
        }
        out[i] = '\0';
        s_reject_msg[0] = '\0';
        have = 1U;
    }
    Drv_Critical_Exit(primask);

    return have;
}

void AppVehicle_GetStatus(app_vehicle_status_t *out)
{
    uint32_t primask;

    if (out == 0) { return; }

    primask = Drv_Critical_Enter();
    out->engine_on        = s_engine_on;
    out->gear             = s_gear;
    out->speed_kmh        = s_speed_kmh;
    out->distance_units   = s_distance_units;
    out->adas_braking     = s_adas_braking;
    out->brake_held       = s_brake_held;
    out->battery_permille = s_battery_permille;
    out->battery_low      = s_battery_low;
    out->battery_critical = s_battery_critical;
    Drv_Critical_Exit(primask);
}

void AppVehicle_Init(void)
{
    s_gear = APP_GEAR_P;
    s_engine_on = 0U;
    s_speed_kmh = 0U;
    s_battery_permille = APP_BATTERY_START_PERMILLE;
    s_batt_drain_accum = 0U;
    s_reject_msg[0] = '\0';
}

/* ---------------------------------------------------------------------------
 * Input events
 * ------------------------------------------------------------------------- */
void AppVehicle_OnEngineToggle(uint8_t pressed)
{
    if (pressed == 0U) { return; }

    if (s_engine_on == 0U)
    {
        if (s_battery_critical == 1U)
        {
            SetRejectMsg("ENGINE START BLOCKED (BATTERY CRITICAL)");
            s_engine_flash_ticks = APP_BLOCKED_FLASH_TICKS;
        }
        else
        {
            s_engine_on = 1U;
            s_gear      = APP_GEAR_P;
        }
    }
    else
    {
        if ((s_gear == APP_GEAR_P) && (s_speed_kmh == 0U))
        {
            s_engine_on = 0U;
        }
        else
        {
            SetRejectMsg("ENGINE OFF BLOCKED (need GEAR=P, SPD=0)");
            s_engine_flash_ticks = APP_BLOCKED_FLASH_TICKS;
        }
    }
}

void AppVehicle_OnShiftUp(uint8_t pressed)
{
    if ((pressed == 0U) || (s_engine_on != 1U)) { return; }

    if (s_speed_kmh != 0U)
    {
        SetRejectMsg("SHIFT BLOCKED (SPEED != 0)");
        s_gear_flash_ticks = APP_BLOCKED_FLASH_TICKS;
    }
    else if (s_gear == APP_GEAR_D)
    {
        /* top of the sequence - silent no-op */
    }
    else if ((s_gear == APP_GEAR_P) && (s_brake_held == 0U))
    {
        SetRejectMsg("SHIFT P->R BLOCKED (BRAKE REQUIRED)");
        s_gear_flash_ticks = APP_BLOCKED_FLASH_TICKS;
    }
    else
    {
        s_gear = (app_gear_t)((uint8_t)s_gear + 1U);
    }
}

void AppVehicle_OnShiftDown(uint8_t pressed)
{
    if ((pressed == 0U) || (s_engine_on != 1U)) { return; }

    if (s_speed_kmh != 0U)
    {
        SetRejectMsg("SHIFT BLOCKED (SPEED != 0)");
        s_gear_flash_ticks = APP_BLOCKED_FLASH_TICKS;
    }
    else if (s_gear == APP_GEAR_P)
    {
        /* bottom of the sequence - silent no-op */
    }
    else
    {
        s_gear = (app_gear_t)((uint8_t)s_gear - 1U);
    }
}

void AppVehicle_OnBrake(uint8_t pressed)
{
    s_brake_held = (pressed != 0U) ? 1U : 0U;   /* a held LEVEL, not an edge */
}

/* 'R' / 'r' over UART -> battery back to 100%. Runs at the same IRQ priority as
   the TIM3 tick, so it can never interleave with Step100ms(). */
static void Battery_Reset(void)
{
    s_battery_permille = APP_BATTERY_START_PERMILLE;
    s_batt_drain_accum = 0U;
    s_battery_critical = 0U;
    s_battery_low      = 0U;
    SetRejectMsg("BATTERY RESET TO 100%");
}

void AppVehicle_OnRxByte(uint8_t byte)
{
    if ((byte == (uint8_t)APP_CMD_BATTERY_RESET_UPPER) ||
        (byte == (uint8_t)APP_CMD_BATTERY_RESET_LOWER))
    {
        Battery_Reset();
    }
}

/* ---------------------------------------------------------------------------
 * 100ms control step, split into small pieces
 * ------------------------------------------------------------------------- */
static uint16_t ComputeBaseTarget(uint32_t accel_raw, uint16_t max_d_kmh, uint16_t max_r_kmh)
{
    uint16_t target = 0U;

    if (s_engine_on == 1U)
    {
        switch (s_gear)
        {
            case APP_GEAR_D: target = (uint16_t)((accel_raw * max_d_kmh) / DRV_ADC_MAX_COUNT); break;
            case APP_GEAR_R: target = (uint16_t)((accel_raw * max_r_kmh) / DRV_ADC_MAX_COUNT); break;
            case APP_GEAR_P:
            case APP_GEAR_N:
            default:         target = 0U; break;
        }
    }
    return target;
}

static void UpdateBattery(uint16_t target_speed, uint8_t braking_now)
{
    uint32_t cost;

    if (s_engine_on != 1U) { return; }   /* parked: no self-discharge */

    cost = APP_BATT_IDLE_DRAIN_PER_TICK;
    cost += (uint32_t)s_speed_kmh / APP_BATT_SPEED_DIVISOR;

    if (target_speed > s_speed_kmh)
    {
        uint32_t surge = (uint32_t)(target_speed - s_speed_kmh) / APP_BATT_ACCEL_DIVISOR;
        cost += (surge > APP_BATT_ACCEL_MAX_EXTRA) ? APP_BATT_ACCEL_MAX_EXTRA : surge;
    }
    if (braking_now == 1U)
    {
        cost += (s_adas_braking == 1U) ? APP_BATT_ADAS_BRAKE_COST : APP_BATT_MANUAL_BRAKE_COST;
    }
    if (s_gear == APP_GEAR_R)
    {
        cost += APP_BATT_REVERSE_EXTRA;
    }

    s_batt_drain_accum += cost;
    while ((s_batt_drain_accum >= APP_BATT_DRAIN_ACCUM_SCALE) && (s_battery_permille > 0U))
    {
        s_batt_drain_accum -= APP_BATT_DRAIN_ACCUM_SCALE;
        s_battery_permille--;
    }

    if (s_battery_permille == 0U)
    {
        /* Fully depleted: forced shutdown regardless of gear/speed */
        s_batt_drain_accum = 0U;
        s_engine_on = 0U;
        s_gear      = APP_GEAR_P;
        SetRejectMsg("BATTERY DEPLETED - ENGINE SHUTDOWN");
        s_engine_flash_ticks = APP_BLOCKED_FLASH_TICKS;
    }
}

static void RampSpeed(uint16_t target_speed, uint8_t braking_now)
{
    uint16_t speed = s_speed_kmh;

    if (speed < target_speed)
    {
        uint16_t step = APP_SPEED_ACCEL_STEP_KMH_PER_TICK;
        speed = (uint16_t)(((target_speed - speed) > step) ? (speed + step) : target_speed);
    }
    else if (speed > target_speed)
    {
        uint16_t step = (braking_now == 1U) ? APP_SPEED_DECEL_STEP_BRAKE_KMH_PER_TICK
                                            : APP_SPEED_DECEL_STEP_COAST_KMH_PER_TICK;
        speed = (uint16_t)(((speed - target_speed) > step) ? (speed - step) : target_speed);
    }
    else
    {
        /* already at target */
    }
    s_speed_kmh = speed;
}

static void UpdateOutputs(void)
{
    uint8_t brake_light = (uint8_t)((s_brake_held == 1U) || (s_adas_braking == 1U) ||
                                    (s_battery_critical == 1U));
    Drv_Led_Write(DRV_LED_BRAKE, brake_light);

    if (s_engine_flash_ticks > 0U)
    {
        s_engine_flash_ticks--;
        Drv_Led_Toggle(DRV_LED_ENGINE);
    }
    else
    {
        Drv_Led_Write(DRV_LED_ENGINE, s_engine_on);
    }

    if (s_gear_flash_ticks > 0U)
    {
        s_gear_flash_ticks--;
        Drv_Led_Toggle(DRV_LED_GEAR0);
        Drv_Led_Toggle(DRV_LED_GEAR1);
    }
    else
    {
        Drv_Led_Write(DRV_LED_GEAR0, (uint8_t)(((uint8_t)s_gear & 0x1U) != 0U));
        Drv_Led_Write(DRV_LED_GEAR1, (uint8_t)(((uint8_t)s_gear & 0x2U) != 0U));
    }
}

/* ADAS auto-brake request: forward obstacle in D, rear obstacle in R.
   Same distance sensor for both; the threshold per direction is in app_config.h. */
static uint8_t IsAdasBrakeRequired(void)
{
    uint8_t required = 0U;

    if (s_engine_on == 1U)
    {
        if ((s_gear == APP_GEAR_D) &&
            (s_distance_units < APP_SAFE_DISTANCE_THRESHOLD_UNITS))
        {
            required = 1U;
        }
        else if ((s_gear == APP_GEAR_R) &&
                 (s_distance_units < APP_SAFE_DISTANCE_REVERSE_THRESHOLD_UNITS))
        {
            required = 1U;
        }
        else
        {
            /* P / N, or obstacle still far enough */
        }
    }
    return required;
}

void AppVehicle_Step100ms(void)
{
    uint32_t accel_raw    = (uint32_t)Drv_Adc_GetAccelRaw();
    uint32_t light_raw    = (uint32_t)Drv_Adc_GetLightRaw();
    uint16_t target_speed;
    uint8_t  braking_now  = 0U;
    uint16_t max_d_kmh    = APP_SPEED_MAX_D_KMH;
    uint16_t max_r_kmh    = APP_SPEED_MAX_R_KMH;

    /* LDR is inverted: darker -> higher raw -> smaller "distance" (0 = closest) */
    s_distance_units = (uint16_t)((((uint32_t)DRV_ADC_MAX_COUNT - light_raw) * 100U) /
                                  (uint32_t)DRV_ADC_MAX_COUNT);

    s_battery_critical = (s_battery_permille <= APP_BATTERY_CRITICAL_PERMILLE) ? 1U : 0U;
    s_battery_low      = ((s_battery_permille <= APP_BATTERY_LOW_PERMILLE) &&
                          (s_battery_critical == 0U)) ? 1U : 0U;

    if (s_battery_low == 1U)   /* limp mode */
    {
        max_d_kmh = APP_SPEED_MAX_D_KMH / 2U;
        max_r_kmh = APP_SPEED_MAX_R_KMH / 2U;
    }

    target_speed = ComputeBaseTarget(accel_raw, max_d_kmh, max_r_kmh);

    s_adas_braking = 0U;
    if (IsAdasBrakeRequired() == 1U)
    {
        target_speed   = 0U;
        s_adas_braking = 1U;
        braking_now    = 1U;
    }

    if (s_brake_held == 1U)        /* brake has priority over the pedal */
    {
        target_speed = 0U;
        braking_now  = 1U;
    }

    if (s_battery_critical == 1U)  /* forced stop, same as ADAS */
    {
        target_speed = 0U;
        braking_now  = 1U;
    }

    UpdateBattery(target_speed, braking_now);
    RampSpeed(target_speed, braking_now);
    UpdateOutputs();
}

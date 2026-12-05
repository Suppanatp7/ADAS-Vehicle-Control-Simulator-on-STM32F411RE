#ifndef APP_CONFIG_H
#define APP_CONFIG_H

/**
 * app_config.h - every tunable of the vehicle application (no hardware here).
 */

#define APP_ASSIGNMENT_ID                       (14U)
#define APP_SAFE_DISTANCE_THRESHOLD_UNITS       (50U + APP_ASSIGNMENT_ID)   /* 64 on the 0-100 scale */
#define APP_SAFE_DISTANCE_REVERSE_THRESHOLD_UNITS (APP_SAFE_DISTANCE_THRESHOLD_UNITS) /* auto-brake in R; lower it for a shorter rear stop distance */

/* ---- Speed model ---- */
#define APP_SPEED_MAX_D_KMH                     (200U)
#define APP_SPEED_MAX_R_KMH                     (30U)
#define APP_SPEED_ACCEL_STEP_KMH_PER_TICK       (4U)
#define APP_SPEED_DECEL_STEP_COAST_KMH_PER_TICK (4U)
#define APP_SPEED_DECEL_STEP_BRAKE_KMH_PER_TICK (15U)

/* ---- Blocked-action feedback ---- */
#define APP_BLOCKED_FLASH_TICKS                 (3U)
#define APP_REJECT_MSG_LEN                      (48U)

/* ---- Telemetry ---- */
#define APP_TX_BUF_LEN                          (200U)
#define APP_TELEMETRY_REFRESH_DIVIDER           (5U)    /* control tick = 100ms -> frame every 500ms */

/* ---- Battery model: permille, 1000 = 100.0% ---- */
#define APP_BATTERY_START_PERMILLE              (1000U)
#define APP_BATTERY_LOW_PERMILLE                (200U)   /* limp mode: half max speed       */
#define APP_BATTERY_CRITICAL_PERMILLE           (50U)    /* forced stop + start blocked     */

#define APP_BATT_DRAIN_ACCUM_SCALE              (12U)
#define APP_BATT_IDLE_DRAIN_PER_TICK            (1U)
#define APP_BATT_SPEED_DIVISOR                  (22U)
#define APP_BATT_ACCEL_DIVISOR                  (30U)
#define APP_BATT_ACCEL_MAX_EXTRA                (3U)
#define APP_BATT_MANUAL_BRAKE_COST              (1U)
#define APP_BATT_ADAS_BRAKE_COST                (2U)
#define APP_BATT_REVERSE_EXTRA                  (1U)

/* ---- UART command characters ---- */
#define APP_CMD_BATTERY_RESET_UPPER             ('R')
#define APP_CMD_BATTERY_RESET_LOWER             ('r')

#endif /* APP_CONFIG_H */

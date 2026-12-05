#include "app_telemetry.h"
#include "app_config.h"
#include "app_vehicle.h"
#include "drv_uart.h"

static char    s_tx_buf[APP_TX_BUF_LEN];
static uint8_t s_tick_count = 0U;

/* ---- bounded string helpers (never write past the buffer) ---- */
static uint16_t AppendStr(char *dst, uint16_t pos, const char *src)
{
    uint16_t i = 0U;

    while ((src[i] != '\0') && ((uint32_t)(pos + i) < ((uint32_t)APP_TX_BUF_LEN - 1U)))
    {
        dst[pos + i] = src[i];
        i++;
    }
    return (uint16_t)(pos + i);
}

static uint16_t AppendUint(char *dst, uint16_t pos, uint32_t val)
{
    char     tmp[11];
    char     num[11];
    uint16_t n = 0U;
    uint16_t i;

    if (val == 0U)
    {
        num[0] = '0';
        n = 1U;
    }
    else
    {
        while (val > 0U)
        {
            tmp[n] = (char)('0' + (val % 10U));
            val /= 10U;
            n++;
        }
        for (i = 0U; i < n; i++)
        {
            num[i] = tmp[n - 1U - i];
        }
    }
    num[n] = '\0';
    return AppendStr(dst, pos, num);
}

static const char *GearToStr(app_gear_t gear)
{
    switch (gear)
    {
        case APP_GEAR_P: return "P";
        case APP_GEAR_R: return "R";
        case APP_GEAR_N: return "N";
        case APP_GEAR_D: return "D";
        default:         return "?";
    }
}

static uint16_t BuildFrame(void)
{
    app_vehicle_status_t st;
    char     reject[APP_REJECT_MSG_LEN];
    uint8_t  have_reject;
    uint16_t pos = 0U;

    AppVehicle_GetStatus(&st);
    have_reject = AppVehicle_TakeRejectMsg(reject, (uint16_t)sizeof(reject));

    pos = AppendStr(s_tx_buf, pos, "\033[2J\033[H");

    pos = AppendStr(s_tx_buf, pos, "BATT: ");
    pos = AppendUint(s_tx_buf, pos, (uint32_t)(st.battery_permille / 10U));
    pos = AppendStr(s_tx_buf, pos, "% | ");

    pos = AppendStr(s_tx_buf, pos, "ENGINE: ");
    pos = AppendStr(s_tx_buf, pos, (st.engine_on == 1U) ? "ON " : "OFF");
    pos = AppendStr(s_tx_buf, pos, " | GEAR: ");
    pos = AppendStr(s_tx_buf, pos, GearToStr(st.gear));
    pos = AppendStr(s_tx_buf, pos, " | SPD: ");
    pos = AppendUint(s_tx_buf, pos, (uint32_t)st.speed_kmh);
    pos = AppendStr(s_tx_buf, pos, " km/hrs ");
    pos = AppendStr(s_tx_buf, pos, " | DIST: ");
    pos = AppendUint(s_tx_buf, pos, (uint32_t)st.distance_units);
    pos = AppendStr(s_tx_buf, pos, " Meter ");

    if (st.adas_braking == 1U)
    {
        pos = AppendStr(s_tx_buf, pos, " | ADAS: BRAKING");
    }
    if (st.battery_critical == 1U)
    {
        pos = AppendStr(s_tx_buf, pos, " | BATTERY: CRITICAL");
    }
    else if (st.battery_low == 1U)
    {
        pos = AppendStr(s_tx_buf, pos, " | BATTERY: LOW");
    }
    pos = AppendStr(s_tx_buf, pos, "\r\n");

    if (have_reject == 1U)
    {
        pos = AppendStr(s_tx_buf, pos, ">> ");
        pos = AppendStr(s_tx_buf, pos, reject);
        pos = AppendStr(s_tx_buf, pos, "\r\n");
    }

    s_tx_buf[pos] = '\0';
    return pos;
}

void AppTelemetry_Init(void)
{
    s_tick_count = 0U;
}

void AppTelemetry_Tick100ms(void)
{
    if (s_tick_count < APP_TELEMETRY_REFRESH_DIVIDER)
    {
        s_tick_count++;
    }
    if (s_tick_count < APP_TELEMETRY_REFRESH_DIVIDER)
    {
        return;
    }

    /* Previous frame still on the wire: keep the buffer intact and the pending
       message unconsumed - just try again on the next tick. */
    if (Drv_Uart_IsBusy() != 0U)
    {
        return;
    }

    s_tick_count = 0U;
    {
        uint16_t len = BuildFrame();
        (void)Drv_Uart_Send(s_tx_buf, len);
    }
}

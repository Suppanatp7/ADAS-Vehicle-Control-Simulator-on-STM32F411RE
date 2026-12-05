#ifndef APP_TELEMETRY_H
#define APP_TELEMETRY_H

/**
 * app_telemetry.h - builds the text frame and hands it to the UART driver.
 */

void AppTelemetry_Init(void);
void AppTelemetry_Tick100ms(void);

#endif /* APP_TELEMETRY_H */

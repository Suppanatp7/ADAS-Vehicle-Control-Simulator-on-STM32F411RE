#ifndef DRV_ADC_H
#define DRV_ADC_H

#include <stdint.h>

/**
 * drv_adc.h - ADC1 (scan, 2 channels) streamed by DMA2 Stream0 (circular).
 * No polling: the application just reads the latest DMA-written samples.
 */


#define DRV_ADC_MAX_COUNT   (4095U)   /* 12-bit, right aligned */

void     Drv_Adc_Init(void);
uint16_t Drv_Adc_GetLightRaw(void);   /* PA1 / CH1 (LDR)        */
uint16_t Drv_Adc_GetAccelRaw(void);   /* PA4 / CH4 (pedal VR)   */

#endif /* DRV_ADC_H */

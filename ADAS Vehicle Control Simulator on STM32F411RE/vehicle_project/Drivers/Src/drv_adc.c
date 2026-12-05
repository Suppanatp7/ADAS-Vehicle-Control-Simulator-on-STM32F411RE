#include "drv_adc.h"
#include "drv_device.h"

static volatile uint16_t s_adc_buf[2];   /* [0] = light (CH1), [1] = accel (CH4) */

static void Adc_Config(void)
{
    ADC1_COMMON->CCR &= ~ADC_CCR_ADCPRE;
    ADC1_COMMON->CCR |= ADC_CCR_ADCPRE_0;

    ADC1->SMPR2 &= ~(ADC_SMPR2_SMP1 | ADC_SMPR2_SMP4);
    ADC1->SMPR2 |= (3UL << ADC_SMPR2_SMP1_Pos) | (3UL << ADC_SMPR2_SMP4_Pos);

    ADC1->SQR1 &= ~ADC_SQR1_L;
    ADC1->SQR1 |= (1UL << ADC_SQR1_L_Pos);            /* 2 conversions */

    ADC1->SQR3 &= ~(ADC_SQR3_SQ1 | ADC_SQR3_SQ2);
    ADC1->SQR3 |= (1UL << ADC_SQR3_SQ1_Pos) | (4UL << ADC_SQR3_SQ2_Pos);

    ADC1->CR1 &= ~ADC_CR1_RES;
    ADC1->CR1 |= ADC_CR1_SCAN;
    ADC1->CR2 |= ADC_CR2_EOCS;
    ADC1->CR2 |= ADC_CR2_CONT | ADC_CR2_DMA | ADC_CR2_DDS;
    ADC1->CR2 |= ADC_CR2_ADON;
}

static void Adc_Dma_Config(void)
{
    DMA2_Stream0->CR &= ~DMA_SxCR_EN;
    while ((DMA2_Stream0->CR & DMA_SxCR_EN) != 0U) { }

    DMA2->LIFCR |= (DMA_LIFCR_CFEIF0 | DMA_LIFCR_CDMEIF0 | DMA_LIFCR_CTEIF0 |
                    DMA_LIFCR_CHTIF0 | DMA_LIFCR_CTCIF0);

    DMA2_Stream0->CR   &= ~DMA_SxCR_CHSEL;            /* channel 0 = ADC1 */
    DMA2_Stream0->PAR   = (uint32_t)&ADC1->DR;
    DMA2_Stream0->M0AR  = (uint32_t)&s_adc_buf[0];
    DMA2_Stream0->NDTR  = 2U;

    DMA2_Stream0->CR &= ~DMA_SxCR_DIR;                /* peripheral -> memory */
    DMA2_Stream0->CR |= DMA_SxCR_MINC;
    DMA2_Stream0->CR &= ~DMA_SxCR_PINC;
    DMA2_Stream0->CR |= DMA_SxCR_CIRC;
    DMA2_Stream0->CR &= ~DMA_SxCR_MSIZE;
    DMA2_Stream0->CR |= DMA_SxCR_MSIZE_0;             /* 16-bit */
    DMA2_Stream0->CR &= ~DMA_SxCR_PSIZE;
    DMA2_Stream0->CR |= DMA_SxCR_PSIZE_0;             /* 16-bit */

    DMA2_Stream0->CR |= DMA_SxCR_EN;
    ADC1->CR2 |= ADC_CR2_SWSTART;
}

void Drv_Adc_Init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
    RCC->AHB1ENR |= RCC_AHB1ENR_DMA2EN;
    (void)RCC->AHB1ENR;

    Adc_Config();
    Adc_Dma_Config();
}

uint16_t Drv_Adc_GetLightRaw(void)
{
    return s_adc_buf[0];
}

uint16_t Drv_Adc_GetAccelRaw(void)
{
    return s_adc_buf[1];
}

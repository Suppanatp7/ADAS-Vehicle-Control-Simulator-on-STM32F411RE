#include "drv_uart.h"
#include "drv_device.h"
#include "drv_irq_priority.h"
#include <stddef.h>

#define USART2_BRR_115200   (0x016DU)   /* 42MHz APB1 / 115200 = 22.8125 -> 0x16D */

static volatile uint8_t  s_tx_busy = 0U;
static drv_uart_rx_cb_t  s_rx_cb   = NULL;

static void Usart2_Config(void)
{
    USART2->CR1 &= ~USART_CR1_UE;
    USART2->CR1 &= ~(USART_CR1_M | USART_CR1_PCE | USART_CR1_OVER8);
    USART2->BRR  = USART2_BRR_115200;
    USART2->CR3 |= USART_CR3_DMAT;
    USART2->CR1 |= USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE;
    USART2->CR1 |= USART_CR1_UE;
}

static void Uart_Dma_Config(void)
{
    DMA1_Stream6->CR &= ~DMA_SxCR_EN;
    while ((DMA1_Stream6->CR & DMA_SxCR_EN) != 0U) { }

    DMA1->HIFCR |= (DMA_HIFCR_CFEIF6 | DMA_HIFCR_CDMEIF6 | DMA_HIFCR_CTEIF6 |
                    DMA_HIFCR_CHTIF6 | DMA_HIFCR_CTCIF6);

    DMA1_Stream6->CR  &= ~DMA_SxCR_CHSEL;
    DMA1_Stream6->CR  |= (4UL << DMA_SxCR_CHSEL_Pos);   /* channel 4 = USART2_TX */
    DMA1_Stream6->PAR  = (uint32_t)&USART2->DR;

    DMA1_Stream6->CR &= ~DMA_SxCR_DIR;
    DMA1_Stream6->CR |= DMA_SxCR_DIR_0;                 /* memory -> peripheral */
    DMA1_Stream6->CR |= DMA_SxCR_MINC;
    DMA1_Stream6->CR &= ~DMA_SxCR_PINC;
    DMA1_Stream6->CR &= ~DMA_SxCR_CIRC;
    DMA1_Stream6->CR &= ~DMA_SxCR_MSIZE;                /* 8-bit */
    DMA1_Stream6->CR &= ~DMA_SxCR_PSIZE;                /* 8-bit */
    DMA1_Stream6->CR |= DMA_SxCR_TCIE;
}

void Drv_Uart_Init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;
    RCC->AHB1ENR |= RCC_AHB1ENR_DMA1EN;
    (void)RCC->AHB1ENR;

    Usart2_Config();
    Uart_Dma_Config();

    NVIC_SetPriority(USART2_IRQn,        DRV_PRIO_UART_RX);
    NVIC_EnableIRQ(USART2_IRQn);
    NVIC_SetPriority(DMA1_Stream6_IRQn,  DRV_PRIO_UART_TX_DMA);
    NVIC_EnableIRQ(DMA1_Stream6_IRQn);
}

void Drv_Uart_SetRxCallback(drv_uart_rx_cb_t cb)
{
    s_rx_cb = cb;
}

uint8_t Drv_Uart_IsBusy(void)
{
    return s_tx_busy;
}

uint8_t Drv_Uart_Send(const char *buf, uint16_t len)
{
    if ((s_tx_busy != 0U) || (len == 0U))
    {
        return 0U;
    }

    DMA1_Stream6->CR &= ~DMA_SxCR_EN;
    DMA1->HIFCR |= (DMA_HIFCR_CFEIF6 | DMA_HIFCR_CDMEIF6 | DMA_HIFCR_CTEIF6 |
                    DMA_HIFCR_CHTIF6 | DMA_HIFCR_CTCIF6);

    DMA1_Stream6->M0AR = (uint32_t)buf;
    DMA1_Stream6->NDTR = len;

    s_tx_busy = 1U;
    DMA1_Stream6->CR |= DMA_SxCR_EN;
    return 1U;
}

void USART2_IRQHandler(void)
{
    uint32_t sr = USART2->SR;

    if ((sr & (USART_SR_RXNE | USART_SR_ORE)) != 0U)
    {
        uint8_t byte = (uint8_t)USART2->DR;   /* reading DR clears RXNE / ORE */

        if (((sr & USART_SR_RXNE) != 0U) && (s_rx_cb != NULL))
        {
            s_rx_cb(byte);
        }
    }
}

void DMA1_Stream6_IRQHandler(void)
{
    if ((DMA1->HISR & DMA_HISR_TCIF6) != 0U)
    {
        DMA1->HIFCR |= DMA_HIFCR_CTCIF6;
        s_tx_busy = 0U;
    }
    if ((DMA1->HISR & (DMA_HISR_TEIF6 | DMA_HISR_FEIF6 | DMA_HISR_DMEIF6)) != 0U)
    {
        DMA1->HIFCR |= (DMA_HIFCR_CTEIF6 | DMA_HIFCR_CFEIF6 | DMA_HIFCR_CDMEIF6);
        s_tx_busy = 0U;
    }
}

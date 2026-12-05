#ifndef DRV_UART_H
#define DRV_UART_H

#include <stdint.h>

/**
 * drv_uart.h - USART2 @115200 8N1. TX by DMA1 Stream6, RX by RXNE interrupt.
 */


typedef void (*drv_uart_rx_cb_t)(uint8_t byte);

void    Drv_Uart_Init(void);
void    Drv_Uart_SetRxCallback(drv_uart_rx_cb_t cb);
uint8_t Drv_Uart_IsBusy(void);
/** Starts a DMA transmit. Returns 1 if started, 0 if the previous one is still running.
 *  The buffer must stay untouched until Drv_Uart_IsBusy() returns 0. */
uint8_t Drv_Uart_Send(const char *buf, uint16_t len);

#endif /* DRV_UART_H */

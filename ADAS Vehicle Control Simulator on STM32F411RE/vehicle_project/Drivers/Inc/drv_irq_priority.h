#ifndef DRV_IRQ_PRIORITY_H
#define DRV_IRQ_PRIORITY_H

/**
 * drv_irq_priority.h - every interrupt priority in one table
 * (lower number = higher priority). Grouping: 4 bits preemption.
 */

#define DRV_PRIO_BUTTON_EXTI      (0U)  /* button edges - react instantly         */
#define DRV_PRIO_CONTROL_TIMER    (1U)  /* TIM3 100ms control tick                */
#define DRV_PRIO_UART_RX          (1U)  /* same level as TIM3 on purpose: the RX
                                           command can never preempt the tick     */
#define DRV_PRIO_DEBOUNCE_TIMER   (2U)  /* TIM4 2ms debounce housekeeping         */
#define DRV_PRIO_UART_TX_DMA      (3U)  /* DMA TX complete - lowest               */

#endif /* DRV_IRQ_PRIORITY_H */

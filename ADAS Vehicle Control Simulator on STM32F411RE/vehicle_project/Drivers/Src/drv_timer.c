#include "drv_timer.h"
#include "drv_device.h"
#include "drv_irq_priority.h"
#include <stddef.h>

static drv_timer_cb_t s_timer_cb = NULL;

void Drv_Timer_Init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;
    (void)RCC->APB1ENR;

    /* 84MHz / 8400 = 10kHz; ARR 999 -> 1000 ticks = 100ms */
    TIM3->PSC = 8399U;
    TIM3->ARR = 999U;
    TIM3->CNT = 0U;
    TIM3->EGR |= TIM_EGR_UG;
    TIM3->SR  &= ~TIM_SR_UIF;
    TIM3->DIER |= TIM_DIER_UIE;

    NVIC_SetPriority(TIM3_IRQn, DRV_PRIO_CONTROL_TIMER);
    NVIC_EnableIRQ(TIM3_IRQn);
}

void Drv_Timer_SetCallback(drv_timer_cb_t cb)
{
    s_timer_cb = cb;
}

void Drv_Timer_Start(void)
{
    TIM3->CNT = 0U;
    TIM3->CR1 |= TIM_CR1_CEN;
}

void TIM3_IRQHandler(void)
{
    if ((TIM3->SR & TIM_SR_UIF) != 0U)
    {
        TIM3->SR &= ~TIM_SR_UIF;
        if (s_timer_cb != NULL)
        {
            s_timer_cb();
        }
    }
}

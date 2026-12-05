#include "drv_button.h"
#include "drv_device.h"
#include "drv_irq_priority.h"
#include <stddef.h>

#define BUTTON_DEBOUNCE_TICKS   (15U)   /* 15 x 2ms = 30ms blanking window */

/* EXTI_IMR / EXTI_PR / EXTI_FTSR / EXTI_RTSR all use the same bit per line,
   so one mask per button serves every register. */
static const uint32_t k_line_mask[DRV_BTN_COUNT] =
{
    EXTI_IMR_IM10,   /* SHIFT_UP   PA10 */
    EXTI_IMR_IM3,    /* SHIFT_DOWN PB3  */
    EXTI_IMR_IM5,    /* ENGINE     PB5  */
    EXTI_IMR_IM4     /* BRAKE      PB4  */
};

static drv_button_cb_t        s_button_cb[DRV_BTN_COUNT];
static volatile uint8_t       s_guard[DRV_BTN_COUNT];

static void Exti_Config(void)
{
    /* PA10 -> EXTI10 uses the default Port A mapping; PB3/PB4/PB5 need Port B */
    SYSCFG->EXTICR[0] &= ~(0xFU << 12);
    SYSCFG->EXTICR[0] |=  (0x1U << 12);   /* EXTI3 -> Port B */
    SYSCFG->EXTICR[1] &= ~(0xFU << 0);
    SYSCFG->EXTICR[1] |=  (0x1U << 0);    /* EXTI4 -> Port B */
    SYSCFG->EXTICR[1] &= ~(0xFU << 4);
    SYSCFG->EXTICR[1] |=  (0x1U << 4);    /* EXTI5 -> Port B */
    SYSCFG->EXTICR[2] &= ~(0xFU << 8);    /* EXTI10 -> Port A */

    /* Falling edge = press (active-LOW wiring) for every button */
    EXTI->FTSR |= k_line_mask[DRV_BTN_SHIFT_UP] | k_line_mask[DRV_BTN_SHIFT_DOWN] |
                  k_line_mask[DRV_BTN_ENGINE]   | k_line_mask[DRV_BTN_BRAKE];

    /* Brake is a held level -> also rising edge */
    EXTI->RTSR |= k_line_mask[DRV_BTN_BRAKE];

    EXTI->PR  = k_line_mask[DRV_BTN_SHIFT_UP] | k_line_mask[DRV_BTN_SHIFT_DOWN] |
                k_line_mask[DRV_BTN_ENGINE]   | k_line_mask[DRV_BTN_BRAKE];
    EXTI->IMR |= k_line_mask[DRV_BTN_SHIFT_UP] | k_line_mask[DRV_BTN_SHIFT_DOWN] |
                 k_line_mask[DRV_BTN_ENGINE]   | k_line_mask[DRV_BTN_BRAKE];
}

static void Tim4_Config(void)
{
    /* 84MHz / 8400 = 10kHz; ARR 19 -> 20 ticks = 2ms */
    TIM4->PSC = 8399U;
    TIM4->ARR = 19U;
    TIM4->CNT = 0U;
    TIM4->EGR |= TIM_EGR_UG;
    TIM4->SR  &= ~TIM_SR_UIF;
    TIM4->DIER |= TIM_DIER_UIE;
    TIM4->CR1 |= TIM_CR1_CEN;
}

void Drv_Button_Init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;   /* needed for EXTI port mapping */
    RCC->APB1ENR |= RCC_APB1ENR_TIM4EN;
    (void)RCC->APB1ENR;

    Exti_Config();
    Tim4_Config();

    NVIC_SetPriority(EXTI3_IRQn,       DRV_PRIO_BUTTON_EXTI);
    NVIC_SetPriority(EXTI4_IRQn,       DRV_PRIO_BUTTON_EXTI);
    NVIC_SetPriority(EXTI9_5_IRQn,     DRV_PRIO_BUTTON_EXTI);
    NVIC_SetPriority(EXTI15_10_IRQn,   DRV_PRIO_BUTTON_EXTI);
    NVIC_SetPriority(TIM4_IRQn,        DRV_PRIO_DEBOUNCE_TIMER);

    NVIC_EnableIRQ(EXTI3_IRQn);
    NVIC_EnableIRQ(EXTI4_IRQn);
    NVIC_EnableIRQ(EXTI9_5_IRQn);
    NVIC_EnableIRQ(EXTI15_10_IRQn);
    NVIC_EnableIRQ(TIM4_IRQn);
}

void Drv_Button_SetCallback(drv_button_id_t id, drv_button_cb_t cb)
{
    if ((uint32_t)id < (uint32_t)DRV_BTN_COUNT)
    {
        s_button_cb[id] = cb;
    }
}

/* Common edge handling: ack, mask the line, start the blanking window, notify. */
static void Button_OnEdge(drv_button_id_t id)
{
    uint8_t pressed = 1U;

    EXTI->PR   = k_line_mask[id];
    EXTI->IMR &= ~k_line_mask[id];
    s_guard[id] = BUTTON_DEBOUNCE_TICKS;

    if (id == DRV_BTN_BRAKE)
    {
        /* One read, only because this edge just fired: tells us which direction. */
        pressed = Drv_Gpio_IsButtonPressed(id);
    }

    if (s_button_cb[id] != NULL)
    {
        s_button_cb[id](pressed);
    }
}

void EXTI15_10_IRQHandler(void)
{
    if ((EXTI->PR & k_line_mask[DRV_BTN_SHIFT_UP]) != 0U) { Button_OnEdge(DRV_BTN_SHIFT_UP); }
}

void EXTI3_IRQHandler(void)
{
    if ((EXTI->PR & k_line_mask[DRV_BTN_SHIFT_DOWN]) != 0U) { Button_OnEdge(DRV_BTN_SHIFT_DOWN); }
}

void EXTI9_5_IRQHandler(void)
{
    if ((EXTI->PR & k_line_mask[DRV_BTN_ENGINE]) != 0U) { Button_OnEdge(DRV_BTN_ENGINE); }
}

void EXTI4_IRQHandler(void)
{
    if ((EXTI->PR & k_line_mask[DRV_BTN_BRAKE]) != 0U) { Button_OnEdge(DRV_BTN_BRAKE); }
}

/* 2ms housekeeping: re-arm each line when its blanking window has elapsed. */
void TIM4_IRQHandler(void)
{
    uint32_t i;

    if ((TIM4->SR & TIM_SR_UIF) == 0U) { return; }
    TIM4->SR &= ~TIM_SR_UIF;

    for (i = 0U; i < (uint32_t)DRV_BTN_COUNT; i++)
    {
        if (s_guard[i] > 0U)
        {
            s_guard[i]--;
            if (s_guard[i] == 0U)
            {
                EXTI->PR   = k_line_mask[i];
                EXTI->IMR |= k_line_mask[i];

                if ((i == (uint32_t)DRV_BTN_BRAKE) && (s_button_cb[i] != NULL))
                {
                    /* Resync the held level: an edge during the blanking window was lost. */
                    s_button_cb[i](Drv_Gpio_IsButtonPressed(DRV_BTN_BRAKE));
                }
            }
        }
    }
}

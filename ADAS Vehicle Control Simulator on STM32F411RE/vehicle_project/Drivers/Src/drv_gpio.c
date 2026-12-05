#include "drv_gpio.h"
#include "drv_device.h"

#define MODE_INPUT    (0x0UL)
#define MODE_OUTPUT   (0x1UL)
#define MODE_AF       (0x2UL)
#define MODE_ANALOG   (0x3UL)
#define PULL_NONE     (0x0UL)
#define PULL_UP       (0x1UL)
#define SPEED_MEDIUM  (0x1UL)
#define SPEED_FAST    (0x2UL)
#define AF_USART2     (0x7UL)

typedef struct
{
    GPIO_TypeDef *port;
    uint8_t       pin;
} pin_t;

static const pin_t k_led[DRV_LED_COUNT] =
{
    { GPIOA, 5U },   /* DRV_LED_GEAR0  */
    { GPIOA, 6U },   /* DRV_LED_GEAR1  */
    { GPIOA, 7U },   /* DRV_LED_ENGINE */
    { GPIOB, 6U }    /* DRV_LED_BRAKE  */
};

static const pin_t k_btn[DRV_BTN_COUNT] =
{
    { GPIOA, 10U },  /* DRV_BTN_SHIFT_UP   */
    { GPIOB, 3U  },  /* DRV_BTN_SHIFT_DOWN */
    { GPIOB, 5U  },  /* DRV_BTN_ENGINE     */
    { GPIOB, 4U  }   /* DRV_BTN_BRAKE      */
};

static void SetMode(GPIO_TypeDef *port, uint8_t pin, uint32_t mode)
{
    uint32_t sh = (uint32_t)pin * 2U;
    port->MODER = (port->MODER & ~(0x3UL << sh)) | (mode << sh);
}

static void SetPull(GPIO_TypeDef *port, uint8_t pin, uint32_t pull)
{
    uint32_t sh = (uint32_t)pin * 2U;
    port->PUPDR = (port->PUPDR & ~(0x3UL << sh)) | (pull << sh);
}

static void SetSpeed(GPIO_TypeDef *port, uint8_t pin, uint32_t speed)
{
    uint32_t sh = (uint32_t)pin * 2U;
    port->OSPEEDR = (port->OSPEEDR & ~(0x3UL << sh)) | (speed << sh);
}

static void SetAlternate(GPIO_TypeDef *port, uint8_t pin, uint32_t af)
{
    uint32_t idx = (uint32_t)pin >> 3U;
    uint32_t sh  = ((uint32_t)pin & 0x7U) * 4U;
    port->AFR[idx] = (port->AFR[idx] & ~(0xFUL << sh)) | (af << sh);
}

void Drv_Gpio_Init(void)
{
    uint32_t i;

    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOBEN;
    (void)RCC->AHB1ENR;   /* read-back: make sure the clock is running */

    /* Buttons: inputs with pull-up (EXTI, not polling, reads them) */
    for (i = 0U; i < (uint32_t)DRV_BTN_COUNT; i++)
    {
        SetMode(k_btn[i].port, k_btn[i].pin, MODE_INPUT);
        SetPull(k_btn[i].port, k_btn[i].pin, PULL_UP);
    }

    /* Analog inputs: PA1 (light), PA4 (accelerator) */
    SetMode(GPIOA, 1U, MODE_ANALOG);  SetPull(GPIOA, 1U, PULL_NONE);
    SetMode(GPIOA, 4U, MODE_ANALOG);  SetPull(GPIOA, 4U, PULL_NONE);

    /* LEDs: push-pull outputs, initially off */
    for (i = 0U; i < (uint32_t)DRV_LED_COUNT; i++)
    {
        SetMode(k_led[i].port, k_led[i].pin, MODE_OUTPUT);
        SetSpeed(k_led[i].port, k_led[i].pin, SPEED_MEDIUM);
        k_led[i].port->OTYPER &= ~(1UL << k_led[i].pin);
        Drv_Led_Write((drv_led_t)i, 0U);
    }

    /* USART2: PA2 = TX, PA3 = RX */
    SetMode(GPIOA, 2U, MODE_AF); SetAlternate(GPIOA, 2U, AF_USART2); SetSpeed(GPIOA, 2U, SPEED_FAST);
    SetMode(GPIOA, 3U, MODE_AF); SetAlternate(GPIOA, 3U, AF_USART2);
}

void Drv_Led_Write(drv_led_t led, uint8_t on)
{
    if ((uint32_t)led >= (uint32_t)DRV_LED_COUNT) { return; }

    if (on != 0U) { k_led[led].port->BSRR = (1UL << k_led[led].pin); }
    else          { k_led[led].port->BSRR = (1UL << (k_led[led].pin + 16U)); }
}

void Drv_Led_Toggle(drv_led_t led)
{
    if ((uint32_t)led >= (uint32_t)DRV_LED_COUNT) { return; }

    if ((k_led[led].port->ODR & (1UL << k_led[led].pin)) != 0U) { Drv_Led_Write(led, 0U); }
    else                                                        { Drv_Led_Write(led, 1U); }
}

uint8_t Drv_Gpio_IsButtonPressed(drv_button_id_t id)
{
    if ((uint32_t)id >= (uint32_t)DRV_BTN_COUNT) { return 0U; }

    return ((k_btn[id].port->IDR & (1UL << k_btn[id].pin)) == 0U) ? 1U : 0U;
}

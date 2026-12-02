/* cam87 - vector table, reset handler and clock setup (ST library SystemInit,
 * "SetSysClockTo48" variant: PLL = HSE x 6. With the 12 MHz clock coming from
 * the FT2232H this gives 72 MHz, not 48.) */
#include "stm32f103.h"

extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
int main(void);

void SPI2_IRQHandler(void);
void TIM3_IRQHandler(void);
void TIM4_IRQHandler(void);

static void SetSysClock(void)
{
    volatile uint32_t StartUpCounter = 0, HSEStatus = 0;

    RCC->CR |= 0x00010000;                              /* HSEON */
    do {
        HSEStatus = RCC->CR & 0x00020000;               /* HSERDY */
        StartUpCounter++;
    } while (HSEStatus == 0 && StartUpCounter != 0x500);

    HSEStatus = (RCC->CR & 0x00020000) ? 1 : 0;
    if (HSEStatus == 1) {
        FLASH->ACR |= 0x10;                             /* prefetch          */
        FLASH->ACR &= ~0x03u;
        FLASH->ACR |= 0x01;                             /* 1 wait state (!)  */
        RCC->CFGR |= 0;                                 /* HCLK  = SYSCLK    */
        RCC->CFGR |= 0;                                 /* PCLK2 = HCLK      */
        RCC->CFGR |= 0x00000400;                        /* PCLK1 = HCLK / 2  */
        RCC->CFGR &= ~0x003F0000u;
        RCC->CFGR |= 0x00110000;                        /* PLL = HSE x 6     */
        RCC->CR |= 0x01000000;                          /* PLLON             */
        while ((RCC->CR & 0x02000000) == 0) { }
        RCC->CFGR &= ~0x03u;
        RCC->CFGR |= 0x02;                              /* SYSCLK = PLL      */
        while ((RCC->CFGR & 0x0C) != 0x08) { }
    }
    /* HSE missing: the firmware silently keeps running on the 8 MHz HSI */
}

static void SystemInit(void)
{
    RCC->CR   |= 0x00000001;
    RCC->CFGR &= 0xF8FF0000;
    RCC->CR   &= 0xFEF6FFFF;
    RCC->CR   &= 0xFFFBFFFF;
    RCC->CFGR &= 0xFF80FFFF;
    RCC->CIR   = 0x009F0000;
    SetSysClock();
    SCB_VTOR   = 0x08000000;
}

void Reset_Handler(void)
{
    uint32_t *src, *dst;

    SystemInit();
    for (src = &_sidata, dst = &_sdata; dst < &_edata; ) *dst++ = *src++;
    for (dst = &_sbss; dst < &_ebss; ) *dst++ = 0;
    main();
    for (;;) { }
}

void Default_Handler(void) { for (;;) { } }

typedef void (*vector_t)(void);
#define D Default_Handler
__attribute__((section(".isr_vector"), used))
const vector_t vectors[16 + 43] = {
    (vector_t)&_estack, Reset_Handler, D, D, D, D, D, 0, 0, 0, 0, D, D, 0, D, D,
    /* IRQ 0..28 */
    D, D, D, D, D, D, D, D, D, D, D, D, D, D, D, D, D, D, D, D, D, D, D, D, D, D, D, D, D,
    TIM3_IRQHandler,            /* 29 */
    TIM4_IRQHandler,            /* 30 */
    D, D, D, D, D,              /* 31..35 */
    SPI2_IRQHandler,            /* 36 */
    D, D, D, D, D, D            /* 37..42 */
};

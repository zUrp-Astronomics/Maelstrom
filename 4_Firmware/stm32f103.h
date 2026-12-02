/* Minimal STM32F103 register map - only what the cam87 firmware touches. */
#ifndef STM32F103_H
#define STM32F103_H
#include <stdint.h>

typedef struct { volatile uint32_t CRL, CRH, IDR, ODR, BSRR, BRR, LCKR; } GPIO_t;
typedef struct { volatile uint32_t CR, CFGR, CIR, APB2RSTR, APB1RSTR, AHBENR, APB2ENR, APB1ENR, BDCR, CSR; } RCC_t;
typedef struct { volatile uint32_t ACR, KEYR, OPTKEYR, SR, CR, AR, RESERVED, OBR, WRPR; } FLASH_t;
typedef struct { volatile uint16_t CR1, r0, CR2, r1, SR, r2, DR, r3, CRCPR, r4, RXCRCR, r5, TXCRCR, r6, I2SCFGR, r7, I2SPR, r8; } SPI_t;
typedef struct { volatile uint16_t CR1, r0, CR2, r1, SMCR, r2, DIER, r3, SR, r4, EGR, r5, CCMR1, r6, CCMR2, r7,
                 CCER, r8, CNT, r9, PSC, r10, ARR, r11, RCR, r12; } TIM_t;

#define GPIOA  ((GPIO_t  *)0x40010800)
#define GPIOB  ((GPIO_t  *)0x40010C00)
#define GPIOC  ((GPIO_t  *)0x40011000)
#define RCC    ((RCC_t   *)0x40021000)
#define FLASH  ((FLASH_t *)0x40022000)
#define SPI2   ((SPI_t   *)0x40003800)
#define TIM3   ((TIM_t   *)0x40000400)
#define TIM4   ((TIM_t   *)0x40000800)
#define NVIC_ISER ((volatile uint32_t *)0xE000E100)
#define SCB_VTOR  (*(volatile uint32_t *)0xE000ED08)

#define TIM3_IRQn 29
#define TIM4_IRQn 30
#define SPI2_IRQn 36
#endif

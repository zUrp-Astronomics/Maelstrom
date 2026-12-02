/*
 * cam87 firmware - source reconstructed from "cam87 v1.0.bin" (GRIM, 6487 bytes,
 * STM32F103C8T6, built with IAR + ST Standard Peripheral Library).
 *
 * Function and variable names follow GRIM's cam86 firmware (cam86.c, ATmega328)
 * wherever the logic is the same. Comments "[0x08000xxx]" give the address of
 * the corresponding routine in the original binary, "@0x200000xx" the address
 * of the variable in RAM.
 *
 * Pin map (cam87 schematic):
 *   PA0 WR#   PA1 CK1   PA2 CK2   PA3 ACK   PA4 S3(RG)   PA5 S2(H2,LH)   PA6 S1(H1)
 *   PB0 F0(XV4)  PB1 F1(XSG3)  PB2 F2(XV3)  PB5 F3(XSG1)  PB6 F4(XV1)  PB7 F5(XV2)
 *   PB8 F6(XSUB) PB9 F7(15V switch)  PB10 PELT  PB11 TEMP (DS18B20, open drain)
 *   PB12 NSS (tied to GND)  PB13 SCK  PB14 MISO  PB15 MOSI   (SPI2 slave <- FT2232H port B)
 *   PC13 SL  PC14 SD  PC15 SC   (AD9826 serial port)
 *   OSC_IN <- 12 MHz clock of the FT2232H  => SYSCLK = 12 MHz x 6 = 72 MHz
 */
#include "stm32f103.h"

/* ---- timing.S ---------------------------------------------------------- */
void delay_loop(uint32_t n);
void hclock(uint32_t n);
void pixel_dummy(uint32_t n);
void pixel_read(uint32_t n);
void pixel_dummy_bin(uint32_t n);
void pixel_read_bin(uint32_t n);

/* ---- user tunables ----------------------------------------------------- */
#define KP              (-0.01)         /* integral gain, per 1/16 degC, per second   */
#define U_START         60.0f           /* regulator start value                       */
#define SETTINGS_PAGE   0x08003C00u     /* flash page 15: persistent settings          */

/* GPIOB bits */
#define PB_15V          0x0200
#define PB_PELT         0x0400
#define PB_TEMP         0x0800
/* GPIOC bits */
#define PC_SL           0x2000
#define PC_SD           0x4000
#define PC_SC           0x8000

/* ---- variables (same layout / initial values as the original) ---------- */
volatile uint32_t timFlag   = 1;        /* @0x20000000 set by TIM4 (256 Hz)            */
float             E;                    /* @0x20000004 regulation error                */
volatile uint32_t spiCount;             /* @0x20000008 byte index in the SPI frame     */
volatile uint32_t y0;                   /* @0x2000000c ROI StartY                      */
volatile uint32_t dy;                   /* @0x20000010 ROI NumY                        */
volatile uint32_t expoz;                /* @0x20000014 exposure, ms                    */
float             U;                    /* @0x20000018 regulator output (see main)     */
volatile uint32_t frameReq;             /* @0x2000001c command 0x1b pending            */
volatile uint32_t off15vReq;            /* @0x20000020 command 0x3b pending            */
volatile int16_t  sensorTemp = 10;      /* @0x20000024 DS18B20 raw, 1/16 degC          */
volatile uint16_t portB      = 0x0B27;  /* @0x20000026 shadow of GPIOB->ODR            */
volatile uint16_t parcom;               /* @0x20000028 command parameter               */
volatile uint16_t spiOut;               /* @0x2000002a answer shifted out on MISO      */
volatile int16_t  targetTemp;           /* @0x2000002c 1/16 degC          (persistent) */
volatile uint16_t coolerOn;             /* @0x2000002e                    (persistent) */
volatile uint16_t adGain;               /* @0x20000030 AD9826 PGA  0..63  (persistent) */
volatile int16_t  adOffset;             /* @0x20000032 AD9826 offset      (persistent) */
volatile uint16_t coolerPower;          /* @0x20000034 (int)U                          */
volatile uint8_t  command;              /* @0x20000036                                 */
volatile uint8_t  pwmCount;             /* @0x20000037 +1 at each TIM4 tick            */
volatile uint8_t  saveReq;              /* @0x20000038 settings must be written        */
volatile uint8_t  bining;               /* @0x20000039                                 */

void initCamera(void);
void frame(void);
void shift(void);
void shift2(void);
void shift3(void);
void clearline(void);
void clearframe(void);
void zad2(int32_t ms);

/* =========================================================================
 *  small delays
 * ========================================================================= */
static void zad(void)        { delay_loop(25); }        /* [0x08000c10] ~1.9 us  */
static void zadReset(void)   { delay_loop(8000); }      /* [0x080004c6] ~0.55 ms */

/* Peltier software PWM: 256 steps, period 1 s (pwmCount is incremented by TIM4).
 * PELT is high while pwmCount > U  => duty = (255 - U) / 256.                */
static inline void coolerPWM(void)
{
    if (coolerOn == 1) {
        if ((float)pwmCount > U) portB |= PB_PELT;
        else                     portB &= ~PB_PELT;
    } else {
        portB &= ~PB_PELT;
    }
}

/* [0x08000c1a] wait ms milliseconds, keeps the Peltier PWM running */
void zad2(int32_t ms)
{
    if (ms < 1) return;
    do {
        coolerPWM();
        GPIOB->ODR = portB;
        delay_loop(14400);
    } while (--ms);
}

/* =========================================================================
 *  DS18B20 on PB11
 * ========================================================================= */
static void resetDS12B20(void)
{
    GPIOB->ODR &= ~PB_TEMP;
    zadReset();
    GPIOB->ODR |= PB_TEMP;
    zadReset();
}

/* [0x080004d2] */
static void wbyte(uint8_t byte)
{
    uint8_t i;
    for (i = 0; i < 8; i++) {
        GPIOB->ODR &= ~PB_TEMP;
        delay_loop(30);
        GPIOB->ODR |= ((uint32_t)byte << 11) & PB_TEMP;
        delay_loop(500);
        GPIOB->ODR |= PB_TEMP;
        delay_loop(1200);
        byte >>= 1;
    }
}

/* [0x08000530] */
static uint8_t rbyte(void)
{
    uint8_t i, buf = 0;
    for (i = 0; i < 8; i++) {
        buf >>= 1;
        GPIOB->ODR &= ~PB_TEMP;
        delay_loop(30);
        GPIOB->ODR |= PB_TEMP;
        delay_loop(70);
        buf |= (GPIOB->IDR >> 4) & 0x80;
        delay_loop(430);
        delay_loop(1200);
    }
    return buf;
}

/* [0x08000596] 12 bit resolution */
static void initDS12B20(void)
{
    resetDS12B20();
    wbyte(0xcc);                /* skip ROM          */
    zadReset();
    wbyte(0x4e);                /* write scratchpad  */
    wbyte(0x00);
    wbyte(0x00);
    wbyte(0x7f);
    zadReset();
}

/* [0x080005dc] */
static void convertDS12B20(void)
{
    resetDS12B20();
    wbyte(0xcc);
    wbyte(0x44);                /* start conversion  */
}

/* [0x08000608] */
static uint16_t readDS12B20(void)
{
    uint16_t t;
    resetDS12B20();
    wbyte(0xcc);
    wbyte(0xbe);                /* read scratchpad   */
    t  = rbyte();
    t += 256 * rbyte();
    return t;
}

/* =========================================================================
 *  AD9826 serial port (bit banged on GPIOC)        [0x080009ac]
 *  reg 0 configuration, 1 mux, 2..4 PGA R/G/B, 5..7 offset R/G/B
 * ========================================================================= */
static void AD9826(uint8_t adr, uint16_t val)
{
    uint16_t w;
    int i;

    GPIOC->ODR &= ~PC_SL;
    w = (((adr & 7) << 12) + (val & 0x1ff)) & 0x7fff;       /* bit15 = 0: write */
    for (i = 0; i < 16; i++) {
        if (w & 0x8000) GPIOC->ODR |= PC_SD;
        else            GPIOC->ODR &= ~PC_SD;
        GPIOC->ODR |= PC_SC;
        w <<= 1;
        GPIOC->ODR &= ~PC_SC;
    }
    GPIOC->ODR &= ~PC_SD;
    GPIOC->ODR |= PC_SL;
    delay_loop(100);
}

/* =========================================================================
 *  persistent settings in flash page 15 (ST library FLASH_* routines)
 * ========================================================================= */
enum { FLASH_BUSY = 1, FLASH_ERROR_PG, FLASH_ERROR_WRP, FLASH_COMPLETE, FLASH_TIMEOUT };

static uint8_t flashStatus(void)
{
    if (FLASH->SR & 0x01) return FLASH_BUSY;
    if (FLASH->SR & 0x04) return FLASH_ERROR_PG;
    if (FLASH->SR & 0x10) return FLASH_ERROR_WRP;
    return FLASH_COMPLETE;
}

static uint8_t flashWait(uint32_t timeout)
{
    uint8_t status = flashStatus();
    while (status == FLASH_BUSY && timeout != 0) {
        status = flashStatus();
        timeout--;
    }
    if (timeout == 0) status = FLASH_TIMEOUT;
    return status;
}

static uint8_t flashErasePage(uint32_t addr)
{
    uint8_t status = flashWait(0xB0000);
    if (status == FLASH_COMPLETE) {
        FLASH->CR |= 0x02;                      /* PER  */
        FLASH->AR  = addr;
        FLASH->CR |= 0x40;                      /* STRT */
        status = flashWait(0xB0000);
        FLASH->CR &= 0x1FFD;
    }
    return status;
}

static uint8_t flashProgramWord(uint32_t addr, uint32_t data)
{
    uint8_t status = flashWait(0x2000);
    if (status == FLASH_COMPLETE) {
        FLASH->CR |= 0x01;                      /* PG   */
        *(volatile uint16_t *)addr = (uint16_t)data;
        status = flashWait(0x2000);
        if (status == FLASH_COMPLETE) {
            *(volatile uint16_t *)(addr + 2) = (uint16_t)(data >> 16);
            status = flashWait(0x2000);
        }
        FLASH->CR &= 0x1FFE;
    }
    return status;
}

/* [0x08000954] */
static void saveSettings(void)
{
    FLASH->KEYR = 0x45670123;
    FLASH->KEYR = 0xCDEF89AB;
    flashErasePage(SETTINGS_PAGE);
    flashProgramWord(SETTINGS_PAGE + 0,  (uint32_t)(int32_t)targetTemp);
    flashProgramWord(SETTINGS_PAGE + 4,  coolerOn);
    flashProgramWord(SETTINGS_PAGE + 8,  adGain);
    flashProgramWord(SETTINGS_PAGE + 12, (uint32_t)(int32_t)adOffset);
    FLASH->CR |= 0x80;                          /* LOCK */
}

/* =========================================================================
 *  CCD vertical clocks (CXD1267 on GPIOB, written through BSRR)
 *    set:   0x01 F0   0x02 F1   0x04 F2   0x20 F3   0x40 F4   0x80 F5   0x100 F6
 *    reset: same << 16
 * ========================================================================= */

/* [0x08000c90] one vertical shift (two sensor lines drop in the H register) */
void shift(void)
{
    GPIOB->BSRR = 0x00040000; zad();
    GPIOB->BSRR = 0x00000040; zad();
    GPIOB->BSRR = 0x00010000; zad();
    GPIOB->BSRR = 0x00000080; zad();
    GPIOB->BSRR = 0x00400000; zad();
    GPIOB->BSRR = 0x00000004; zad();
    GPIOB->BSRR = 0x00800000; zad();
    GPIOB->BSRR = 0x00000001; zad();
}

/* [0x08000ce0] read-out pulses: photodiodes -> vertical registers (end of exposure) */
void shift2(void)
{
    shift();
    GPIOB->BSRR = 0x00200000; zad(); zad(); zad(); zad();
    GPIOB->BSRR = 0x00040020; zad();
    GPIOB->BSRR = 0x00020040; zad(); zad(); zad(); zad();
    GPIOB->BSRR = 0x00000002; zad();
    GPIOB->BSRR = 0x00010080; zad();
    GPIOB->BSRR = 0x00400000; zad();
    GPIOB->BSRR = 0x00000004; zad();
    GPIOB->BSRR = 0x00800000; zad();
    GPIOB->BSRR = 0x00000001; zad();
}

/* [0x08000d58] shift with a substrate pulse: empties the photodiodes (start of exposure) */
void shift3(void)
{
    GPIOB->BSRR = 0x00040000; zad();
    GPIOB->BSRR = 0x00000040; zad();
    GPIOB->BSRR = 0x01010000; zad(); zad();
    GPIOB->BSRR = 0x00000080; zad(); zad();
    GPIOB->BSRR = 0x00400000; zad(); zad();
    GPIOB->BSRR = 0x00000104; zad();
    GPIOB->BSRR = 0x00800000; zad();
    GPIOB->BSRR = 0x00000001; zad();
}

/* [0x08000dc0] flush the horizontal register */
void clearline(void)
{
    hclock(6160);
}

/* [0x08000dcc] flush the vertical registers */
void clearframe(void)
{
    uint32_t x = 1040;
    do {
        shift();
    } while (--x);
    clearline();
}

/* [0x08000b18] exposure (short ones) + read-out of the frame to the FT2232H FIFO */
void frame(void)
{
    uint32_t y;

    if ((int32_t)expoz >= 20) {
        if ((int32_t)expoz < 501) {
            shift3();
            zad2((int32_t)expoz - 17);
        }
        /* expoz > 500: the exposure was started by command 0x3b and is timed by the PC */
        clearframe();
    } else {
        clearframe();
        shift3();
        zad2((int32_t)expoz);
    }

    shift2();

    y = y0 + 10;                        /* dark lines + ROI */
    do {
        shift();
    } while (--y);
    pixel_dummy(6160);

    y = dy;
    do {
        coolerPWM();
        GPIOB->ODR = portB;
        shift();
        hclock(49);
        if (bining == 0) {
            pixel_dummy(4);
            pixel_read(6000);           /* 12000 bytes per line */
        } else {
            pixel_dummy_bin(4);
            pixel_read_bin(1500);       /*  3000 bytes per line */
        }
        hclock(100);
    } while (--y);
}

/* =========================================================================
 *  command channel: SPI2 slave, 3 bytes per frame (command, param hi, param lo)
 *  The command is executed by the TIM3 interrupt, 0.75 ms after the first byte.
 * ========================================================================= */

/* [0x08000a20] */
static void execCommand(void)
{
    switch (command) {
    case 0x1b:                          /* read frame                      */
        frameReq = 1;
        break;
    case 0x3b:                          /* start long exposure, 15 V off   */
        off15vReq = 1;
        break;
    case 0x4b:                          /* ROI StartY                      */
        y0 = parcom;
        break;
    case 0x5b:                          /* ROI NumY                        */
        dy = parcom;
        break;
    case 0x6b:                          /* exposure, ms                    */
        expoz = parcom;
        break;
    case 0x8b:                          /* binning                         */
        bining = (uint8_t)parcom;
        break;
    case 0x9b:                          /* cooler on/off                   */
        coolerOn = parcom;
        saveReq = 1;
        break;
    case 0xab:                          /* target temperature              */
        targetTemp = (int16_t)parcom;
        saveReq = 1;
        break;
    case 0xdb:                          /* init MCU                        */
        initCamera();
        break;
    case 0xe0:                          /* AD9826 gain                     */
        AD9826(3, parcom);
        adGain = parcom;
        saveReq = 1;
        break;
    case 0xe1:                          /* AD9826 offset                   */
        AD9826(6, parcom);
        adOffset = (int16_t)parcom;
        saveReq = 1;
        break;
    default:
        break;
    }
}

/* [0x0800074e] */
void SPI2_IRQHandler(void)
{
    TIM3->CR1 |= 1;                             /* start the frame time-out */

    if (spiCount == 0) {
        command = (uint8_t)SPI2->DR;
        if (command == 0xbf) spiOut = (uint16_t)sensorTemp;
        if (command == 0xbe) spiOut = (uint16_t)targetTemp;
        if (command == 0xbd) spiOut = coolerOn;
        if (command == 0xbc) spiOut = adGain;
        if (command == 0xbb) spiOut = (uint16_t)adOffset;
        if (command == 0xba) spiOut = coolerPower;
        SPI2->DR = (uint16_t)(spiOut / 256);
    }
    if (spiCount == 1) {
        parcom = (uint16_t)(SPI2->DR * 256);
        SPI2->DR = spiOut;
    }
    if (spiCount == 2) {
        parcom = (uint16_t)(SPI2->DR + parcom);
    }
    if ((int32_t)spiCount < 3) spiCount++;
}

/* [0x0800083c] end of SPI frame */
void TIM3_IRQHandler(void)
{
    TIM3->SR  = (uint16_t)~1;
    TIM3->CNT = 0;
    TIM3->CR1 &= 0xFFFE;
    spiCount = 0;
    execCommand();
}

/* [0x0800086c] 256 Hz tick */
void TIM4_IRQHandler(void)
{
    TIM4->SR = (uint16_t)~1;
    pwmCount++;
    timFlag = 1;
}

/* =========================================================================
 *  init
 * ========================================================================= */

/* [0x08000890] */
void initCamera(void)
{
    command  = 0;
    parcom   = 0;
    bining   = 0;
    spiCount = 0;
    U        = U_START;
    y0       = 0;
    dy       = 2048;
    expoz    = 0;

    GPIOA->ODR = 0x40;
    GPIOB->ODR = portB;
    GPIOC->ODR = PC_SL;

    initDS12B20();

    targetTemp = (int16_t) *(volatile uint32_t *)(SETTINGS_PAGE + 0);
    coolerOn   = (uint16_t)*(volatile uint32_t *)(SETTINGS_PAGE + 4);
    adGain     = (uint16_t)*(volatile uint32_t *)(SETTINGS_PAGE + 8);
    adOffset   = (int16_t) *(volatile uint32_t *)(SETTINGS_PAGE + 12);

    AD9826(0, 0x58);
    AD9826(1, 0xa0);
    AD9826(3, adGain);
    AD9826(6, (uint16_t)adOffset);
}

/* ST library GPIO_Init(): cnf = 4 bit CRL/CRH field for every pin of the mask */
static void gpioInit(GPIO_t *port, uint16_t pins, uint32_t cnf)
{
    uint32_t reg, i;

    if (pins & 0x00ff) {
        reg = port->CRL;
        for (i = 0; i < 8; i++)
            if (pins & (1u << i))
                reg = (reg & ~(0xFu << (4 * i))) | (cnf << (4 * i));
        port->CRL = reg;
    }
    if (pins > 0x00ff) {
        reg = port->CRH;
        for (i = 0; i < 8; i++)
            if (pins & (1u << (i + 8)))
                reg = (reg & ~(0xFu << (4 * i))) | (cnf << (4 * i));
        port->CRH = reg;
    }
}

static void nvicEnable(uint32_t irq)
{
    NVIC_ISER[irq >> 5] = 1u << (irq & 31);
}

/* [0x08000de2] */
int main(void)
{
    RCC->APB2ENR |= 0x0004;                     /* GPIOA */
    RCC->APB2ENR |= 0x0008;                     /* GPIOB */
    RCC->APB2ENR |= 0x0010;                     /* GPIOC */
    RCC->APB1ENR |= 0x4000;                     /* SPI2  */
    RCC->APB1ENR |= 0x0002;                     /* TIM3  */
    RCC->APB1ENR |= 0x0004;                     /* TIM4  */
    RCC->APB2ENR |= 0x0001;                     /* AFIO  */

    gpioInit(GPIOB, 0xE000, 0xB);               /* SPI2: AF push-pull 50 MHz      */
    gpioInit(GPIOA, 0x007F, 0x3);               /* pixel clocks: out push-pull    */
    gpioInit(GPIOB, 0x07E7, 0x3);               /* CXD1267, 15 V, PELT            */
    gpioInit(GPIOB, 0x0800, 0x7);               /* DS18B20: out open-drain        */
    gpioInit(GPIOC, 0xE000, 0x3);               /* AD9826 serial port             */

    /* SPI2: slave, 8 bit, mode 0, MSB first, software NSS (selected) */
    SPI2->CR1 = (SPI2->CR1 & 0x3040) | 0x0200 | 0x0008;
    SPI2->I2SCFGR &= 0xF7FF;
    SPI2->CRCPR = 0;
    SPI2->CR1 |= 0x0040;                        /* SPE */

    /* TIM3: 72 MHz / 9 / 6001 -> 0.75 ms, SPI frame time-out */
    TIM3->CR1 &= 0xFC8F;
    TIM3->ARR = 6000;
    TIM3->PSC = 8;
    TIM3->EGR = 1;
    /* TIM4: 72 MHz / 250 / 1126 -> 255.8 Hz, PWM step */
    TIM4->CR1 &= 0xFC8F;
    TIM4->ARR = 1125;
    TIM4->PSC = 249;
    TIM4->EGR = 1;

    SPI2->CR2 |= 0x40;                          /* RXNE interrupt   */
    nvicEnable(SPI2_IRQn);
    TIM3->DIER |= 1;                            /* update interrupt */
    nvicEnable(TIM3_IRQn);
    TIM4->DIER |= 1;
    nvicEnable(TIM4_IRQn);

    initCamera();
    TIM4->CR1 |= 1;

    for (;;) {
        if (pwmCount == 0) {                    /* once per second */
            sensorTemp = (int16_t)readDS12B20();
            convertDS12B20();
            if (coolerOn == 1) {
                /* integral regulator. U is the OFF part of the PWM period:
                 * too warm -> E > 0 -> U decreases -> PELT stays high longer */
                E = (float)(sensorTemp - targetTemp);
                U = (float)(E * KP + U);
                if (U < -1.0f)  U = -1.0f;
                if (U > 255.0f) U = 255.0f;
                coolerPower = (uint16_t)(int32_t)U;
            }
            if (saveReq == 1) {
                saveSettings();
                saveReq = 0;
            }
        }

        coolerPWM();

        if (frameReq) {
            portB |= PB_15V;                    /* CCD amplifier supply on */
            GPIOB->ODR = portB;
            zad2(50);
            frame();
            frameReq = 0;
        }
        if (off15vReq == 1) {
            shift3();                           /* exposure starts here    */
            portB &= ~PB_15V;                   /* amplifier off: no glow  */
            off15vReq = 0;
        }
        GPIOB->ODR = portB;

        if (timFlag == 1) {                     /* idle: keep the vertical registers clean */
            shift();
            timFlag = 0;
        }
    }
}

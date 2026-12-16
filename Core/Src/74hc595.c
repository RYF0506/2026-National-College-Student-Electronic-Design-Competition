/**
 * 74HC595 四位数码管驱动 (诊断版)
 * STM32F407VET6
 *
 * 修改下面的宏来适配你的硬件, 改一个试一个:
 *   - HC595_BIT_ORDER:  1=MSB先发  0=LSB先发
 *   - HC595_ORDER:      1=段码先(第一片靠近MCU)  0=位选先
 *   - HC595_SEG_POL:    1=共阴  0=共阳
 *   - HC595_DIG_POL:    1=位选低有效  0=位选高有效
 */

#include "74hc595.h"

/* =================== 配置宏 — 改这里!!! ================== */
#define HC595_BIT_ORDER  1  /* 1=MSB first,  0=LSB first */
#define HC595_ORDER      1  /* 1=段码先发,   0=位选先发    */
#define HC595_SEG_POL    0  /* 1=共阴极,     0=共阳极      */
#define HC595_DIG_POL    0  /* 1=低电平选中, 0=高电平选中   */
/* ========================================================= */

/* 共阴极段码表 0~F */
static const uint8_t SEG_TABLE_CA[] = {
    0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07,
    0x7F, 0x6F, 0x77, 0x7C, 0x39, 0x5E, 0x79, 0x71,
};

/* 共阳极段码表 (CA取反) */
static const uint8_t SEG_TABLE_CC[] = {
    0xC0, 0xF9, 0xA4, 0xB0, 0x99, 0x92, 0x82, 0xF8,
    0x80, 0x90, 0x88, 0x83, 0xC6, 0xA1, 0x86, 0x8E,
};

/* 最终使用的段码表指针 */
const uint8_t *SEG_CODE = NULL;

/* 位选码 — 可切换 */
static uint8_t digit_sel_buf[4];

/* ===================== 全局变量 ===================== */
uint8_t g_disp_buf[4]    = {0, 0, 0, 0};
uint8_t g_disp_scan_pos  = 0;

/* 动态导出的位选表 (兼容原接口, 实际用 digit_sel_buf) */
const uint8_t *DIGIT_SEL = digit_sel_buf;

/* ===================== 引脚宏 ===================== */
#define SCLK_SET()  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_6, GPIO_PIN_SET)
#define SCLK_CLR()  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_6, GPIO_PIN_RESET)
#define DIO_SET()   HAL_GPIO_WritePin(GPIOC, GPIO_PIN_7, GPIO_PIN_SET)
#define DIO_CLR()   HAL_GPIO_WritePin(GPIOC, GPIO_PIN_7, GPIO_PIN_RESET)
#define RCLK_SET()  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_8, GPIO_PIN_SET)
#define RCLK_CLR()  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_8, GPIO_PIN_RESET)

/* ===================== 初始化 ===================== */
void HC595_Init(void)
{
    /* 选段码表 */
    SEG_CODE = HC595_SEG_POL ? SEG_TABLE_CA : SEG_TABLE_CC;

    /* 位选码 */
    if (HC595_DIG_POL) {
        digit_sel_buf[0] = 0xFE; /* 千: 1111 1110 */
        digit_sel_buf[1] = 0xFD; /* 百: 1111 1101 */
        digit_sel_buf[2] = 0xFB; /* 十: 1111 1011 */
        digit_sel_buf[3] = 0xF7; /* 个: 1111 0111 */
    } else {
        digit_sel_buf[0] = 0x01; /* 千: 0000 0001 */
        digit_sel_buf[1] = 0x02; /* 百: 0000 0010 */
        digit_sel_buf[2] = 0x04; /* 十: 0000 0100 */
        digit_sel_buf[3] = 0x08; /* 个: 0000 1000 */
    }
}

/* ===================== 发送一个字节 ===================== */
void HC595_SendByte(uint8_t byte)
{
    if (HC595_BIT_ORDER) {
        /* MSB first */
        for (int8_t i = 7; i >= 0; i--) {
            SCLK_CLR();
            DIO_SET();  /* 默认高 */  /* 这里有个小trick：先设值再重新判断 */
            if (byte & (1 << i)) DIO_SET(); else DIO_CLR();
            SCLK_SET();
        }
    } else {
        /* LSB first */
        for (int8_t i = 0; i <= 7; i++) {
            SCLK_CLR();
            if (byte & (1 << i)) DIO_SET(); else DIO_CLR();
            SCLK_SET();
        }
    }
}

/* ===================== 锁存 ===================== */
void HC595_Latch(void)
{
    RCLK_CLR();
    RCLK_SET();
}

/* ===================== 显示一位 ===================== */
void HC595_DisplayDigit(uint8_t pos, uint8_t num)
{
    if (pos > 3 || num > 15) return;
    if (SEG_CODE == NULL) HC595_Init();

    if (HC595_ORDER) {
        HC595_SendByte(SEG_CODE[num]);
        HC595_SendByte(DIGIT_SEL[pos]);
    } else {
        HC595_SendByte(DIGIT_SEL[pos]);
        HC595_SendByte(SEG_CODE[num]);
    }
    HC595_Latch();
}

/* ===================== 更新显示缓冲区 ===================== */
void HC595_DisplayNum(uint16_t num)
{
    uint16_t val = (num > 9999) ? 9999 : num;
    g_disp_buf[3] = val / 1000;
    g_disp_buf[2] = (val / 100) % 10;
    g_disp_buf[1] = (val / 10) % 10;
    g_disp_buf[0] = val % 10;

    if (SEG_CODE == NULL) HC595_Init();
}

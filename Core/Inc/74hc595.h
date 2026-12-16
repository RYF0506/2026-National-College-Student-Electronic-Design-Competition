/**
 * 74HC595 四位数码管驱动头文件
 * STM32F407VET6
 *
 * 引脚连接:
 *   SCLK → PC6 (移位时钟 SRCLK/SH_CP)
 *   DIO  → PC7 (串行数据 SER/DS)
 *   RCLK → PC8 (锁存时钟 RCLK/ST_CP)
 */

#ifndef __74HC595_H
#define __74HC595_H

#include "main.h"

/* 段码表指针 (由 HC595_Init 根据 HC595_SEG_POL 设定) */
extern const uint8_t *SEG_CODE;

/* 位选码数组指针 */
extern const uint8_t *DIGIT_SEL;

/* 显示缓冲区 [千位, 百位, 十位, 个位] */
extern uint8_t g_disp_buf[4];

/* 当前扫描位置 (0~3) */
extern uint8_t g_disp_scan_pos;

void HC595_Init(void);
void HC595_SendByte(uint8_t byte);
void HC595_Latch(void);
void HC595_DisplayDigit(uint8_t pos, uint8_t num);
void HC595_DisplayNum(uint16_t num);

#endif

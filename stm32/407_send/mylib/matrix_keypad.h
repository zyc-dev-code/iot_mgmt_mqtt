#ifndef __MATRIX_KEYPAD_H
#define __MATRIX_KEYPAD_H

#include "stm32f4xx.h"


/*
    矩阵键盘
    PWM1  PA6   -> C4
    PWM2  PC12  -> C3
    PWM3  PC11  -> C2
    PWM4  PC10  -> C1
    PWM5  PC9   -> R1
    PWM6  PC8   -> R2
    PWM7  PC7   -> R3
    PWM8  PC6   -> R4
*/

// 初始化矩阵键盘 GPIO
void matrix_keypad_init(void);

// 扫描键盘，返回按键值（0~15），无按键返回 0xFF
uint8_t matrix_keypad_scan(void);

#endif


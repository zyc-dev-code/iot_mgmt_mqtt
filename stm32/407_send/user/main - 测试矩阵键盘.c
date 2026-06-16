#include "delay.h"
#include "lcd.h"
#include "matrix_keypad.h"
#include <stdio.h>

int main(void)
{
    uint8_t key;
    char display_buf[32];

    // 系统初始化
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    delay_init();
    LCD_Init();

    // 矩阵键盘初始化
    matrix_keypad_init();

    // LCD 清屏并显示提示
    BRUSH_COLOR = BLACK;
    BACK_COLOR = BLACK;
    LCD_Clear(BACK_COLOR);
    LCD_DisplayString_color(80, 20, 24, (u8*)"Matrix Key Test", GREEN, BLACK);
    LCD_DisplayString_color(60, 80, 24, (u8*)"Press any key", YELLOW, BLACK);
    LCD_DisplayString_color(60, 120, 24, (u8*)">>>", CYAN, BLACK);

    while (1)
    {
        key = matrix_keypad_scan();
        if (key != 0xFF)
        {
            // 清除之前的按键显示区域（覆盖）
            LCD_DisplayString_color(60, 160, 24, (u8*)"                ", BLACK, BLACK);
            // 显示当前按下的按键值
            sprintf(display_buf, "Key: %d", key);
            LCD_DisplayString_color(60, 160, 24, (u8*)display_buf, RED, BLACK);
            // 可选：蜂鸣器或 LED 提示（需取消注释）
            // buzzer_on(); delay_ms(100); buzzer_off();
        }
        delay_ms(50);  // 适当降低扫描频率
    }
}


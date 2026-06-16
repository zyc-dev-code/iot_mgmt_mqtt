#include "matrix_keypad.h"
#include "bitband.h"
#include "delay.h"

// 行引脚（输出）
#define ROW1_PIN   9    // PC9
#define ROW2_PIN   8    // PC8
#define ROW3_PIN   7    // PC7
#define ROW4_PIN   6    // PC6

#define ROW_PORT   GPIOC

// 列引脚（输入，内部上拉）
#define COL1_PIN   10   // PC10 -> C1
#define COL2_PIN   11   // PC11 -> C2
#define COL3_PIN   12   // PC12 -> C3
#define COL4_PIN   6    // PA6  -> C4

#define COL1_PORT  GPIOC
#define COL2_PORT  GPIOC
#define COL3_PORT  GPIOC
#define COL4_PORT  GPIOA

// 使用 bitband 宏简化操作（需要根据你的 bitband.h 调整）
#define ROW1_OUT(x)   PCOut(ROW1_PIN) = (x)
#define ROW2_OUT(x)   PCOut(ROW2_PIN) = (x)
#define ROW3_OUT(x)   PCOut(ROW3_PIN) = (x)
#define ROW4_OUT(x)   PCOut(ROW4_PIN) = (x)

#define COL1_IN()     PCIn(COL1_PIN)
#define COL2_IN()     PCIn(COL2_PIN)
#define COL3_IN()     PCIn(COL3_PIN)
#define COL4_IN()     PAIn(COL4_PIN)

// 按键映射表（行优先，可根据实际布局修改）
static const uint8_t key_map[4][4] = {
    {0, 1, 2, 3},
    {4, 5, 6, 7},
    {8, 9, 10, 11},
    {12, 13, 14, 15}
};

// 扫描单行，返回按下列号（0~3）或 -1
static int8_t scan_row(uint8_t row)
{
    // 所有行输出高电平
    ROW1_OUT(1);
    ROW2_OUT(1);
    ROW3_OUT(1);
    ROW4_OUT(1);

    // 将指定行拉低
    switch(row)
    {
        case 0: ROW1_OUT(0); break;
        case 1: ROW2_OUT(0); break;
        case 2: ROW3_OUT(0); break;
        case 3: ROW4_OUT(0); break;
        default: return -1;
    }

    delay_us(10);  // 等待电平稳定

    // 检测列输入
    if (COL1_IN() == 0) return 0;
    if (COL2_IN() == 0) return 1;
    if (COL3_IN() == 0) return 2;
    if (COL4_IN() == 0) return 3;

    return -1;
}

// 初始化矩阵键盘 GPIO
void matrix_keypad_init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;

    // 使能 GPIO 时钟
    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOC, ENABLE);
    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA, ENABLE);

    // 配置行线 PC9, PC8, PC7, PC6：推挽输出
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_OUT;
    GPIO_InitStruct.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitStruct.GPIO_PuPd = GPIO_PuPd_NOPULL;
    GPIO_InitStruct.GPIO_Pin = GPIO_Pin_9 | GPIO_Pin_8 | GPIO_Pin_7 | GPIO_Pin_6;
    GPIO_Init(GPIOC, &GPIO_InitStruct);

    // 配置列线
    // PC10, PC11, PC12：上拉输入
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_IN;
    GPIO_InitStruct.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_InitStruct.GPIO_Pin = GPIO_Pin_10 | GPIO_Pin_11 | GPIO_Pin_12;
    GPIO_Init(GPIOC, &GPIO_InitStruct);

    // PA6：上拉输入
    GPIO_InitStruct.GPIO_Pin = GPIO_Pin_6;
    GPIO_Init(GPIOA, &GPIO_InitStruct);

    // 初始所有行输出高电平
    ROW1_OUT(1);
    ROW2_OUT(1);
    ROW3_OUT(1);
    ROW4_OUT(1);
}

// 扫描整个键盘，返回按键值（0~15）或 0xFF
uint8_t matrix_keypad_scan(void)
{
    int8_t row, col;

    for (row = 0; row < 4; row++)
    {
        col = scan_row(row);
        if (col != -1)
        {
            delay_ms(20);  // 去抖动
            col = scan_row(row);
            if (col != -1)
            {
                // 可选：等待按键释放，避免重复触发
                // while (scan_row(row) != -1);
                uint8_t key = key_map[row][col];
                return 15 - key;   // 反转键值：15→0, 14→1, ..., 0→15
            }
        }
    }
    return 0xFF;
}


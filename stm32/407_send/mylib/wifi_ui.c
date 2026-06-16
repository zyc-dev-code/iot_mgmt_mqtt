/*----------------------------------------------------------------------------
 * wifi_ui.c
 * 功能：Wi-Fi 列表选择与密码输入界面，使用矩阵键盘交互
 *      字母模式支持九键输入法（按 S14 确认字母）
 *----------------------------------------------------------------------------*/

#include "wifi_ui.h"
#include "lcd.h"
#include "matrix_keypad.h"
#include "esp8266.h"
#include "delay.h"
#include <string.h>
#include <stdio.h>

/* 按键键值定义（对应 matrix_keypad_scan 返回值，0~15） */
#define KEY_UP          3    /* S4：向上选择 / 退格 */
#define KEY_DOWN        7    /* S8：向下选择 / 字母模式下切换大小写 */
#define KEY_OK          11   /* S12：Wi-Fi 列表选择 / 密码清空 */
#define KEY_CANCEL      15   /* S16：Wi-Fi 列表时返回 / 密码输入时确认 */
#define KEY_MODE        12   /* S13：切换数字/字母输入模式 */
#define KEY_CASE        7    /* S8：字母模式下切换大小写（复用 KEY_DOWN） */
#define KEY_BACK        3    /* S4：退格（复用 KEY_UP） */
#define KEY_BACK_TO_LIST 14  /* S15：返回 Wi-Fi 列表 */
#define KEY_CONFIRM_LETTER 13 /* S14：确认当前选中的字母（九键输入法专用） */

/* 静态变量：用于密码输入状态 */
static char password[32];       /* 存储输入的密码 */
static int pass_len;            /* 当前密码长度 */
static int input_mode;          /* 0:数字模式, 1:字母模式 */
static int case_mode;           /* 0:小写, 1:大写（仅字母模式有效） */
static int last_key;            /* 上次按下的键（预留扩展） */
static int last_key_press_time; /* 上次按键时间（预留扩展） */
static int current_letter_index;/* 当前选中字母索引（预留多按切换） */

/* ---------- 九键输入法待确认状态 ---------- */
static int pending_mode = 0;          /* 0:无待确认, 1:有待确认字母 */
static int pending_key_value = 0;     /* 当前按下的字母键值(0~15) */
static int pending_letter_idx = 0;    /* 当前选中的字母在字符串中的索引 */
static char pending_letter = 0;       /* 当前显示的字母字符 */

/* 数字映射函数：根据键值返回对应数字字符 */
static char get_digit(uint8_t key)
{
    switch (key)
    {
        case 0:  return '1';
        case 1:  return '2';
        case 2:  return '3';
        case 4:  return '4';
        case 5:  return '5';
        case 6:  return '6';
        case 8:  return '7';
        case 9:  return '8';
        case 10: return '9';
        case 13: return '0';
        default: return 0;
    }
}

/* 字母映射表（小写），索引对应按键值 0~15，NULL 表示无映射 */
// 支持 34 个符号
static const char *letter_chars[16] = 
{
    "@!?!#$%&'()*+,-./:;<=>[\\]^_`{|}~|",  "abc",  "def",   NULL,
    "ghi",  "jkl",  "mno",   NULL,
    "pqrs", "tuv",  "wxyz",  NULL,
    NULL,   NULL,   NULL,    NULL
};

/*----------------------------------------------------------------------------
 * 函数：show_password_ui
 * 功能：显示密码输入界面，支持两行自动换行显示，并显示九键输入法待确认字母
 * 参数：无
 * 返回：无
 *----------------------------------------------------------------------------*/
static void show_password_ui(void)
{
    char line1[21];
    char line2[21];
    const char *opts;
    char opt_buf[48];
    int i;
    int len;
    int start_x;
    char ch;
    char ch_str[2];
    int is_highlight;
    
    /* 清除密码显示区域（从 Y=40 到 Y=100 的区域） */
    LCD_Fill_onecolor(90, 40, 320, 240, BLACK);
    
    /* 显示提示文字 */
    LCD_DisplayString_color(20, 60, 16, (u8*)"Password:", RED, BLACK);
    
    /* 清空临时缓冲区 */
    memset(line1, 0, sizeof(line1));
    memset(line2, 0, sizeof(line2));
    
    /* 换行显示密码：每行最多 16 个字符（16号字体） */
    if (pass_len <= 16)
    {
        strncpy(line1, password, pass_len);
        LCD_DisplayString_color(100, 60, 16, (u8*)line1, CYAN, BLACK);
    }
    else
    {
        strncpy(line1, password, 16);
        strncpy(line2, password + 16, pass_len - 16);
        LCD_DisplayString_color(100, 60, 16, (u8*)line1, CYAN, BLACK);
        LCD_DisplayString_color(100, 80, 16, (u8*)line2, CYAN, BLACK);
    }
    
    /* 显示当前输入模式 */
    if (input_mode == 0)
    {
        LCD_DisplayString_color(20, 110, 16, (u8*)"[Num Mode]", GREEN, BLACK);
    }
    else
    {
        if (case_mode)
            LCD_DisplayString_color(20, 110, 16, (u8*)"[ABC Mode]", GREEN, BLACK);
        else
            LCD_DisplayString_color(20, 110, 16, (u8*)"[abc Mode]", GREEN, BLACK);
    }
    
    /* 显示九键输入法待确认字母（如果存在） */
    if (pending_mode && input_mode == 1)
    {
        char pending_buf[32];
        sprintf(pending_buf, "Select: ");
        LCD_DisplayString_color(20, 130, 16, (u8*)pending_buf, YELLOW, BLACK);
        sprintf(pending_buf, "%c", pending_letter);
        LCD_DisplayString_color(80, 130, 16, (u8*)pending_buf, RED, BLACK);
        LCD_DisplayString_color(20, 190, 16, (u8*)"S14:Confirm", YELLOW, BLACK);
        
        
                /* 显示当前按键对应的可选字符列表，高亮当前选中的字符，支持两行显示 */
        opts = letter_chars[pending_key_value];
        if (opts != NULL)
        {
            len = strlen(opts);
            #define MAX_PER_LINE 20   /* 每行最多显示20个字符 */
            
            if (len > MAX_PER_LINE * 2)
            {
                /* 超过两行容量，截断显示，不加高亮 */
                char truncated[24];
                strncpy(truncated, opts, MAX_PER_LINE * 2 - 3);
                truncated[MAX_PER_LINE * 2 - 3] = '\0';
                strcat(truncated, "..");
                sprintf(opt_buf, "Opt: %s", truncated);
                LCD_DisplayString_color(20, 150, 16, (u8*)opt_buf, CYAN, BLACK);
            }
            else
            {
                int row, col;
                int x_offset;
                int y_offset;
                
                /* 第一行：显示 "Opt: " 前缀 */
                LCD_DisplayString_color(20, 150, 16, (u8*)"Opt: ", CYAN, BLACK);
                /* 第二行：显示对齐的空格（5个空格） */
                LCD_DisplayString_color(20, 166, 16, (u8*)"     ", CYAN, BLACK);
                
                /* 逐个字符显示，支持两行 */
                for (i = 0; i < len; i++)
                {
                    row = i / MAX_PER_LINE;   /* 0 或 1 */
                    col = i % MAX_PER_LINE;
                    if (row >= 2) break;      /* 超过两行不显示 */
                    
                    x_offset = 60 + col * 8;   /* "Opt: " 占5字符=40像素，起始X=20+40=60 */
                    y_offset = (row == 0) ? 150 : 166;
                    
                    ch = opts[i];
                    /* 根据大小写模式转换字符 */
                    if (case_mode && (ch >= 'a' && ch <= 'z'))
                    {
                        ch = ch - 'a' + 'A';
                    }
                    ch_str[0] = ch;
                    ch_str[1] = '\0';
                    is_highlight = (i == pending_letter_idx);
                    if (is_highlight)
                    {
                        LCD_DisplayString_color(x_offset, y_offset, 16, (u8*)ch_str, RED, BLACK);
                    }
                    else
                    {
                        LCD_DisplayString_color(x_offset, y_offset, 16, (u8*)ch_str, CYAN, BLACK);
                    }
                }
            }
            #undef MAX_PER_LINE
        }
        
    }
    
    /* 显示操作提示 */
    LCD_DisplayString_color(20, 215, 16, (u8*)"S13:Num/abc   S8:abc/ABC", YELLOW, BLACK);
    LCD_DisplayString_color(20, 235, 16, (u8*)"S16:Connect  S12:Reset", YELLOW, BLACK);
    LCD_DisplayString_color(20, 255, 16, (u8*)" S4:Back     S15:ESC", YELLOW, BLACK);
}

/*----------------------------------------------------------------------------
 * 函数：handle_password_input
 * 功能：处理密码输入界面的按键，支持九键输入法
 * 参数：key - 按下的键值（0~15）
 * 返回：1 - 确认（S16），0 - 取消（S15），-1 - 继续输入
 *----------------------------------------------------------------------------*/
static int handle_password_input(uint8_t key)
{
    char c;
    const char *letters;
    
    /* ========== 九键输入法待确认状态处理 ========== */
    if (pending_mode && input_mode == 1)
    {
        /* 情况1：按下同一个字母键 -> 循环切换字母 */
        if (key == pending_key_value)
        {
            letters = letter_chars[key];
            if (letters)
            {
                int len = strlen(letters);
                pending_letter_idx = (pending_letter_idx + 1) % len;
                c = letters[pending_letter_idx];
                if (case_mode && c >= 'a' && c <= 'z')
                    c = c - 'a' + 'A';
                pending_letter = c;
                show_password_ui();
            }
            return -1;
        }
        /* 情况2：按下确认键 S14 -> 确认当前字母，追加到密码末尾 */
        else if (key == KEY_CONFIRM_LETTER)
        {
            if (pass_len < 31)
            {
                password[pass_len++] = pending_letter;
                password[pass_len] = '\0';
            }
            pending_mode = 0;
            show_password_ui();
            return -1;
        }
        /* 情况3：其他任意键 -> 取消待确认状态，然后重新处理该键 */
        else
        {
            pending_mode = 0;
            show_password_ui();
            /* 递归调用，此时 pending_mode 为 0，会进入下面的正常处理流程 */
            return handle_password_input(key);
        }
    }
    
    /* ========== 正常非待确认状态处理 ========== */
    
    /* 退格键（S4） */
    if (key == KEY_BACK)
    {
        if (pass_len > 0)
        {
            password[--pass_len] = '\0';
            show_password_ui();
        }
        return -1;
    }
    
    /* 确认键（S16） */
    if (key == KEY_CANCEL)
    {
        /* 如果还有待确认字母，先强制确认（防止遗漏） */
        if (pending_mode)
        {
            if (pass_len < 31)
            {
                password[pass_len++] = pending_letter;
                password[pass_len] = '\0';
            }
            pending_mode = 0;
        }
        password[pass_len] = '\0';
        return 1;
    }
    
    /* 重置键（S12）- 清空密码，不退出 */
    if (key == KEY_OK)
    {
        pending_mode = 0;   /* 同时清除待确认状态 */
        pass_len = 0;
        password[0] = '\0';
        show_password_ui();
        return -1;
    }
    
    /* 返回列表键（S15） */
    if (key == KEY_BACK_TO_LIST)
    {
        pending_mode = 0;
        return 0;   // 退出密码输入，回到 Wi-Fi 列表
    }
    
    /* 模式切换键（S13） */
    if (key == KEY_MODE)
    {
        pending_mode = 0;   /* 切换模式时丢弃待确认字母 */
        input_mode = !input_mode;
        show_password_ui();
        return -1;
    }
    
    /* 数字模式输入（直接输入数字） */
    if (input_mode == 0)
    {
        c = get_digit(key);
        if (c != 0 && pass_len < 31)
        {
            password[pass_len++] = c;
            password[pass_len] = '\0';
            show_password_ui();
        }
        return -1;
    }
    
    /* ========== 字母模式输入（进入九键输入法待确认状态） ========== */
    if (input_mode == 1)
    {
        /* 大小写切换键（S8） */
        if (key == KEY_CASE)
        {
            case_mode = !case_mode;
            show_password_ui();
            return -1;
        }
        
        /* 检查当前按键是否有字母映射 */
        letters = letter_chars[key];
        if (letters != NULL)
        {
            /* 进入待确认状态，显示第一个字母 */
            pending_mode = 1;
            pending_key_value = key;
            pending_letter_idx = 0;
            c = letters[0];
            if (case_mode && c >= 'a' && c <= 'z')
                c = c - 'a' + 'A';
            pending_letter = c;
            show_password_ui();
            return -1;
        }
        /* 其他按键（无字母映射）无反应 */
    }
    
    return -1;
}

/*----------------------------------------------------------------------------
 * 函数：wifi_input_password
 * 功能：显示密码输入界面，获取用户输入的密码
 * 参数：pass_buf - 存放密码的缓冲区，max_len - 缓冲区最大长度
 * 返回：1 - 成功输入密码（密码已存入 pass_buf），0 - 用户取消
 *----------------------------------------------------------------------------*/
int wifi_input_password(char *pass_buf, int max_len, const char *ssid)
{
    uint8_t key;
    int ret;
    char ssid_display[33];  /* 存储截断后的 SSID */
    
    /* 初始化静态变量（保持不变） */
    pass_len = 0;
    password[0] = '\0';
    input_mode = 0;
    case_mode = 0;
    last_key = -1;
    last_key_press_time = 0;
    current_letter_index = 0;
    pending_mode = 0;
    pending_key_value = 0;
    pending_letter_idx = 0;
    pending_letter = 0;
    
    /* 清屏并显示标题 */
    LCD_Fill_onecolor(0, 0, 320, 240, BLACK);
    //LCD_DisplayString_color(50, 20, 24, (u8*)"Enter Password", GREEN, BLACK);
    
    /* 显示 Wi-Fi 名称（最多显示一行，16号字体，一行最多约20个字符） */
    if (ssid != NULL && ssid[0] != '\0')
    {
        strncpy(ssid_display, ssid, 20);
        ssid_display[20] = '\0';
        LCD_DisplayString_color(15, 15, 24, (u8*)"WiFi:", GREEN, BLACK);
        LCD_DisplayString_color(90, 15, 24, (u8*)ssid_display, CYAN, BLACK);
    }
    
    show_password_ui();  /* 原有的密码输入界面显示，Y坐标从80开始，不会覆盖SSID */
  
    // 等待所有按键释放
    while (matrix_keypad_scan() != 0xFF);
    delay_ms(100);
  
     /* 主循环：等待按键输入 */
    while (1)
    {
        key = matrix_keypad_scan();
        if (key != 0xFF)
        {
            ret = handle_password_input(key);
            if (ret == 1)   /* 确认 */
            {
                strncpy(pass_buf, password, max_len - 1);
                pass_buf[max_len - 1] = '\0';
                return 1;
            }
            else if (ret == 0)  /* 取消 */
            {
                return 0;
            }
            delay_ms(200);
        }
        delay_ms(50);
    }
}

/* 以下为 Wi-Fi 列表选择函数（未修改，保持不变） */
static int is_chinese_ssid(const char *ssid) 
{
    while (*ssid) {
        if ((unsigned char)*ssid > 0x7F)
            return 1;
        ssid++;
    }
    return 0;
}

int wifi_select_ap(char *ssid_buf, int buf_size)
{
    char ap_list[20][32];
    char filtered_ap_list[20][32];
    int ap_cnt;
    int filtered_cnt = 0;
    int selected;
    int visible_start;
    int visible_rows;
    uint8_t key;
    int i;
    int idx;
    u16 color;
    char buf[32];
    int is_space_only = 1;
    int j = 0;
    
    ap_cnt = esp8266_scan_ap(ap_list, 20);
    if (ap_cnt == 0)
    {
        LCD_DisplayString_color(80, 120, 16, (u8*)"No AP found!", RED, BLACK);
        delay_ms(1500);
        return 0;
    }
    
    for (i = 0; i < ap_cnt; i++)
    {
        if (ap_list[i][0] == '\0') continue;
        is_space_only = 1;
        for (j = 0; ap_list[i][j]; j++) {
            if (ap_list[i][j] != ' ') {
                is_space_only = 0;
                break;
            }
        }
        if (is_space_only) continue;
        
        if (!is_chinese_ssid(ap_list[i]))
        {
            strcpy(filtered_ap_list[filtered_cnt], ap_list[i]);
            filtered_cnt++;
            if (filtered_cnt >= 20) break;
        }
    }
    
    if (filtered_cnt == 0)
    {
        LCD_DisplayString_color(60, 120, 16, (u8*)"No valid AP (non-Chinese) found!", RED, BLACK);
        delay_ms(1500);
        return 0;
    }
    
    selected = 0;
    visible_start = 0;
    visible_rows = 5;
    
    while (1)
    {
        LCD_Fill_onecolor(0, 40, 320, 240, BLACK);
        LCD_DisplayString_color(50, 10, 24, (u8*)"Select Wi-Fi", BLUE, BLACK);
        
        LCD_DisplayString_color(30, 210, 16, (u8*)" S4:UP", YELLOW, BLACK);
        LCD_DisplayString_color(30, 230, 16, (u8*)" S8:DOWN", YELLOW, BLACK);
        LCD_DisplayString_color(30, 250, 16, (u8*)"S12:OK", YELLOW, BLACK);
        LCD_DisplayString_color(30, 270, 16, (u8*)"S16:Reset", YELLOW, BLACK);

        
        for (i = 0; i < visible_rows && (visible_start + i) < filtered_cnt; i++)
        {
            idx = visible_start + i;
            color = (idx == selected) ? RED : GREEN;
            sprintf(buf, "%2d. %s", idx + 1, filtered_ap_list[idx]);
            LCD_DisplayString_color(20, 50 + i * 30, 16, (u8*)buf, color, BLACK);
        }
        
        if (visible_start > 0)
        {
            LCD_DisplayString_color(155, 50, 16, (u8*)"UP", GRAY, BLACK);
        }
        if (visible_start + visible_rows < filtered_cnt)
        {
            LCD_DisplayString_color(155, 50 + (visible_rows - 1) * 30, 16, (u8*)"DOWN", GRAY, BLACK);
        }
        
        key = matrix_keypad_scan();
        if (key != 0xFF)
        {
            if (key == KEY_UP)
            {
                if (selected > 0)
                {
                    selected--;
                    if (selected < visible_start)
                        visible_start = selected;
                }
            }
            else if (key == KEY_DOWN)
            {
                if (selected < filtered_cnt - 1)
                {
                    selected++;
                    if (selected >= visible_start + visible_rows)
                        visible_start = selected - visible_rows + 1;
                }
            }
            else if (key == KEY_OK)
            {
                LCD_Clear(BACK_COLOR);
                
                while (matrix_keypad_scan() != 0xFF);
                delay_ms(50);
                strncpy(ssid_buf, filtered_ap_list[selected], buf_size - 1);
                ssid_buf[buf_size - 1] = '\0';
                return 1;
            }
            else if (key == KEY_CANCEL)
            {
                while (matrix_keypad_scan() != 0xFF);
                delay_ms(50);
                return 0;
            }
            delay_ms(200);
        }
        delay_ms(50);
    }
}


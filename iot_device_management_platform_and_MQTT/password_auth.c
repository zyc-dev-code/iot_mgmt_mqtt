#include <shadow.h>
#include <crypt.h>
#include <ctype.h>
#include "password_auth.h"
#include "iot_gateway.h"
#include "log.h"

// 初始化认证模块 (做一些准备工作, 比如检查 shadow 文件可读性)
int init_password_auth(void)
{
    // 确保有权限读取 /etc/shadow
    if (getspnam(g_config.admin_user) == NULL)
    {
        LOG_ERROR("Cannot read shadow entry for user '%s'", g_config.admin_user);
        return -1;
    }
    LOG_INFO("Password auth module initialized for user '%s'", g_config.admin_user);
    return 0;
}

// 认证用户: 用户名匹配配置中的 admin_user, 密码使用 crypt 校验
int authenticate_user(const char *username, const char *password)
{
    if (!username || !password) 
        return 0;
    
    // 检查用户名是否匹配
    if (strcmp(username, g_config.admin_user) != 0)
        return 0;

    struct spwd *sp = getspnam(username);
    if (!sp) 
        return 0;

    // 使用 crypt 加密输入的密码, 与 shadow 中的密文比较
    char *encrypted = crypt(password, sp->sp_pwdp);
    if (!encrypted)
        return 0;

    return (strcmp(encrypted, sp->sp_pwdp) == 0);
}
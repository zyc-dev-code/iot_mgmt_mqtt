#ifndef PASSWORD_AUTH_H
#define PASSWORD_AUTH_H

int init_password_auth(void);
int authenticate_user(const char *username, const char *password);

#endif
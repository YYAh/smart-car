#ifndef __WIFI_SYS_H
#define __WIFI_SYS_H

#include <stdbool.h>

#define WIFI_CONNECT_TIMEOUT_MS 10000

void wifi_sys_init(void);
bool wifi_is_connected(void);

// [新增]：启动手机 APP 局域网遥控服务端
void app_server_start(void);

#endif /* __WIFI_SYS_H */
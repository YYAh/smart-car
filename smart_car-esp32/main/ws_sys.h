#ifndef __WS_SYS_H
#define __WS_SYS_H

#include <stdbool.h>

void ws_sys_init(void);
void ws_sys_send_text(const char *text);

// 录音状态机控制接口 (消除 undefined reference 编译报错)
void ws_sys_set_record_state(bool state);
bool ws_sys_get_record_state(void);

#endif /* __WS_SYS_H */
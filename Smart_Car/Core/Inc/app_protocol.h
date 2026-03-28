#ifndef __APP_PROTOCOL_H
#define __APP_PROTOCOL_H

#include "main.h"

// 初始化通信监听
void APP_Protocol_Init(void);
// UART 接收完成中断回调挂载点
void APP_Protocol_RxCallback(UART_HandleTypeDef *huart);

#endif /* __APP_PROTOCOL_H */
#include "app_protocol.h"
#include "bsp_motor.h"
#include <string.h>

// 外部引用 CubeMX 生成的 USART2 句柄
extern UART_HandleTypeDef huart2;

static uint8_t rx_byte;          
static char rx_buf[64];          
static uint8_t rx_idx = 0;       

void APP_Protocol_Init(void) {
    // 激活串口 2 的接收中断 (监听 ESP32)
    HAL_UART_Receive_IT(&huart2, &rx_byte, 1);
}

void APP_Protocol_RxCallback(UART_HandleTypeDef *huart) {
    if (huart->Instance == USART2) {
        if (rx_byte == '\n' || rx_byte == '\r') {
            rx_buf[rx_idx] = '\0'; // 闭合字符串
            
            // 路由：解析文本并调用底层 BSP 接口
            if (strncmp(rx_buf, "CMD:F", 5) == 0)      BSP_Car_Action('F');
            else if (strncmp(rx_buf, "CMD:S", 5) == 0) BSP_Car_Action('S');
            else if (strncmp(rx_buf, "CMD:L", 5) == 0) BSP_Car_Action('L');
            else if (strncmp(rx_buf, "CMD:R", 5) == 0) BSP_Car_Action('R');
            
            rx_idx = 0; // 重置游标
        } else if (rx_idx < sizeof(rx_buf) - 1) {
            rx_buf[rx_idx++] = rx_byte; // 压入缓存池
        }
        // 重新挂载单字节中断
        HAL_UART_Receive_IT(&huart2, &rx_byte, 1);
    }
}
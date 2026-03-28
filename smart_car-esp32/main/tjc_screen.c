#include "tjc_screen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "ws_sys.h" 

static const char *TAG = "TJC_SCREEN";

// TJC 屏幕 UART 宏
#define UART_NUM        UART_NUM_2
#define TX_PIN          13
#define RX_PIN          14
#define BAUD_RATE       9600
#define BUF_SIZE        (1024)

// STM32 底盘通信 UART 宏
#define STM32_UART_NUM  UART_NUM_1
#define STM32_TX_PIN    17
#define STM32_RX_PIN    18
#define STM32_BAUD      115200

// [修复 1] 清理了无用的 pending_page_cmd 变量
static uint8_t sleep_state = 0; 
uint8_t g_sys_volume = 50; 

void tjc_send_raw_cmd(const char* cmd) {
    if (cmd == NULL) return;
    uart_write_bytes(UART_NUM, cmd, strlen(cmd));
    const uint8_t end_cmd[3] = {0xFF, 0xFF, 0xFF};
    uart_write_bytes(UART_NUM, end_cmd, 3);
}

// [修复 2] 补全头文件声明的屏幕跳转函数，消除隐式异常
void tjc_screen_jump_page(const char* page_cmd) {
    if (page_cmd == NULL) return;
    tjc_send_raw_cmd(page_cmd);
}

void stm32_send_cmd(const char* cmd) {
    if (cmd == NULL) return;
    uart_write_bytes(STM32_UART_NUM, cmd, strlen(cmd));
    ESP_LOGI(TAG, "TX to STM32: %s", cmd);
}

static void stm32_rx_task(void *arg) {
    uint8_t data[256];
    char line_buf[128];      
    int line_pos = 0;
    
    ESP_LOGI(TAG, "STM32 Telemetry RX Task Started.");
    while (1) {
        int len = uart_read_bytes(STM32_UART_NUM, data, sizeof(data) - 1, pdMS_TO_TICKS(50));
        for (int i = 0; i < len; i++) {
            uint8_t b = data[i];
            if (b == '\n') { 
                line_buf[line_pos] = '\0';
                
                if (strncmp(line_buf, "R:", 2) == 0) {
                    // [修复 3] 内存池从 64 扩容至 256，彻底消除静态边界检查报错
                    char cmd[256]; 
                    snprintf(cmd, sizeof(cmd), "selftest.tRadar.txt=\"%s cm\"", &line_buf[2]);
                    tjc_send_raw_cmd(cmd);
                    
                    float dist = atof(&line_buf[2]);
                    int val = (int)((dist / 400.0) * 100);
                    if(val > 100) val = 100;
                    snprintf(cmd, sizeof(cmd), "selftest.j0.val=%d", val);
                    tjc_send_raw_cmd(cmd);
                }
                else if (strncmp(line_buf, "I:", 2) == 0) {
                    char cmd[256]; // 扩容防截断
                    snprintf(cmd, sizeof(cmd), "selftest.tImu.txt=\"%s\"", &line_buf[2]);
                    tjc_send_raw_cmd(cmd);
                }
                line_pos = 0; 
            } else if (b >= 0x20 && b <= 0x7E) { 
                if (line_pos < sizeof(line_buf) - 1) line_buf[line_pos++] = b;
            }
        }
    }
}

static void tjc_rx_task(void *arg) {
    uint8_t data[BUF_SIZE];
    char line_buf[64];      
    int line_pos = 0;
    char sync_cmd[64];

    while (1) {
        int len = uart_read_bytes(UART_NUM, data, BUF_SIZE - 1, pdMS_TO_TICKS(50));
        for (int i = 0; i < len; i++) {
            uint8_t b = data[i];

            if ((b >= 0x61 && b <= 0x63) || (b >= 0xA0 && b <= 0xF2)) {
                switch (b) {
                    case TJC_EVT_MUSIC_PREV:   ws_sys_send_text("CMD:MUSIC_PREV"); break;
                    case TJC_EVT_MUSIC_TOGGLE: ws_sys_send_text("CMD:MUSIC_TOGGLE"); break;
                    case TJC_EVT_MUSIC_NEXT:   ws_sys_send_text("CMD:MUSIC_NEXT"); break;

                    case TJC_EVT_AUTO_TEST:    ESP_LOGI(TAG, "TJC -> 自动检测"); break;
                    
                    case TJC_EVT_TEST_RADAR:   stm32_send_cmd("TST:RADAR\n"); break;
                    case TJC_EVT_TEST_IMU:     stm32_send_cmd("TST:IMU\n"); break;
                    case TJC_EVT_TEST_MOTOR:   ESP_LOGI(TAG, "TJC -> 电机测试"); break;
                    case TJC_EVT_TEST_TRACK:   ESP_LOGI(TAG, "TJC -> 寻迹测试"); break;
                    
                    case TJC_EVT_AI_JOKE:      ws_sys_send_text("TXT:请给我讲一个极短的冷笑话。"); break;
                    case TJC_EVT_AI_WEATHER:   ws_sys_send_text("TXT:请用极简短的话告诉我今天的天气情况。"); break;
                    case TJC_EVT_AI_CHECK:     ws_sys_send_text("TXT:执行系统自检并报告状态。"); break;

                    case TJC_EVT_AUDIO_SYNC:
                        snprintf(sync_cmd, sizeof(sync_cmd), "setting_audio.h0.val=%d", g_sys_volume);
                        tjc_send_raw_cmd(sync_cmd);
                        snprintf(sync_cmd, sizeof(sync_cmd), "setting_audio.tVoice.txt=\"%d\"", g_sys_volume);
                        tjc_send_raw_cmd(sync_cmd);
                        break;
                    case TJC_EVT_HMI_SYNC:
                        if (sleep_state == 0) tjc_send_raw_cmd("setting_hmi.bSleep.txt=\"5分钟\"");
                        else if (sleep_state == 1) tjc_send_raw_cmd("setting_hmi.bSleep.txt=\"10分钟\"");
                        else tjc_send_raw_cmd("setting_hmi.bSleep.txt=\"常亮\"");
                        break;

                    case TJC_EVT_RECORD_START: 
                        ws_sys_set_record_state(true);
                        ws_sys_send_text("CMD:REC_START");
                        tjc_send_raw_cmd("ai.t0.txt=\"[小智聆听中...]\"");
                        break;
                    case TJC_EVT_SLEEP_CHANGE:
                        if (ws_sys_get_record_state() == true) {
                            ws_sys_set_record_state(false); 
                            ws_sys_send_text("CMD:REC_STOP"); 
                        } else {
                            sleep_state = (sleep_state + 1) % 3;
                            if (sleep_state == 0) tjc_send_raw_cmd("setting_hmi.bSleep.txt=\"5分钟\"");
                            else if (sleep_state == 1) tjc_send_raw_cmd("setting_hmi.bSleep.txt=\"10分钟\"");
                            else tjc_send_raw_cmd("setting_hmi.bSleep.txt=\"常亮\"");
                        }
                        break;

                    case TJC_EVT_SYS_UPDATE:   tjc_send_raw_cmd("setting_sys.bUpdate.txt=\"已是最新\""); break;
                    case TJC_EVT_SYS_RESET:
                        tjc_send_raw_cmd("setting_sys.bReset.txt=\"重启中...\"");
                        vTaskDelay(pdMS_TO_TICKS(1000));
                        esp_restart();
                        break;

                    case TJC_EVT_CAR_START:    stm32_send_cmd("CMD:F\n"); break;
                    case TJC_EVT_CAR_STOP:     stm32_send_cmd("CMD:S\n"); break;
                }
                continue; 
            }

            if (b == 0x0A || b == '\n') { 
                line_buf[line_pos] = '\0';
                if (strncmp(line_buf, "V:", 2) == 0) {
                    g_sys_volume = atoi(&line_buf[2]);
                    if(g_sys_volume > 100) g_sys_volume = 100;
                }
                line_pos = 0; 
            } 
            else if (b >= 0x20 && b <= 0x7E) { 
                if (line_pos < sizeof(line_buf) - 1) line_buf[line_pos++] = b;
            }
        }
    }
}

void tjc_screen_init(void) {
    uart_config_t uart_config = {
        .baud_rate = BAUD_RATE,
        .data_bits = UART_DATA_8_BITS,
        .parity    = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_APB,
    };
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM, BUF_SIZE * 2, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(UART_NUM, &uart_config));
    ESP_ERROR_CHECK(uart_set_pin(UART_NUM, TX_PIN, RX_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));

    uart_config_t stm32_uart_config = {
        .baud_rate = STM32_BAUD,
        .data_bits = UART_DATA_8_BITS,
        .parity    = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_APB,
    };
    ESP_ERROR_CHECK(uart_driver_install(STM32_UART_NUM, 512, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(STM32_UART_NUM, &stm32_uart_config));
    ESP_ERROR_CHECK(uart_set_pin(STM32_UART_NUM, STM32_TX_PIN, STM32_RX_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));

    xTaskCreate(tjc_rx_task, "tjc_rx_task", 4096, NULL, 5, NULL);
    xTaskCreate(stm32_rx_task, "stm32_rx_task", 4096, NULL, 5, NULL);
    
    ESP_LOGI(TAG, "TJC Screen & STM32 Chassis UART Initialized.");
}
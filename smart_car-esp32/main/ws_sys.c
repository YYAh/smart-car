#include "ws_sys.h"
#include <string.h>
#include "esp_websocket_client.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "audio_sys.h"
#include "tjc_screen.h"

static const char *TAG = "WS_SYS";

// 确保这是你电脑当前的 IPv4 地址
#define WS_SERVER_URI "ws://10.39.51.206:8765" 

#ifndef WEBSOCKET_OPCODE_TEXT
#define WEBSOCKET_OPCODE_TEXT   0x01
#endif
#ifndef WEBSOCKET_OPCODE_BINARY
#define WEBSOCKET_OPCODE_BINARY 0x02
#endif

static esp_websocket_client_handle_t client = NULL;
static uint8_t current_op_code = 0; 
static bool g_is_recording = false; 

void ws_sys_set_record_state(bool state) {
    g_is_recording = state;
}

bool ws_sys_get_record_state(void) {
    return g_is_recording;
}

void ws_sys_send_text(const char *text) {
    if (client != NULL && esp_websocket_client_is_connected(client)) {
        esp_websocket_client_send_text(client, text, strlen(text), portMAX_DELAY);
    } else {
        ESP_LOGW(TAG, "WS disconnected, dropped text: %s", text);
    }
}

static void websocket_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data) {
    esp_websocket_event_data_t *data = (esp_websocket_event_data_t *)event_data;
    switch (event_id) {
        case WEBSOCKET_EVENT_CONNECTED:
            ESP_LOGI(TAG, "Connected to Python Edge Gateway.");
            tjc_send_raw_cmd("ai.t0.txt=\"网络已连接，系统就绪\"");
            break;
        case WEBSOCKET_EVENT_DISCONNECTED:
            ESP_LOGW(TAG, "Disconnected from Gateway.");
            tjc_send_raw_cmd("ai.t0.txt=\"网关断开，请检查网络\"");
            break;
        case WEBSOCKET_EVENT_DATA:
            if (data->op_code != 0x00) current_op_code = data->op_code;

            if (current_op_code == WEBSOCKET_OPCODE_TEXT) {
                if (data->op_code != 0x00) {
                    char *received_text = (char *)malloc(data->data_len + 1);
                    if (received_text) {
                        memcpy(received_text, data->data_ptr, data->data_len);
                        received_text[data->data_len] = '\0';
                        if (strncmp(received_text, "CMD_UI_TXT:", 11) == 0) {
                            tjc_send_raw_cmd(received_text + 11); 
                        }
                        free(received_text);
                    }
                }
            }
            else if (current_op_code == WEBSOCKET_OPCODE_BINARY) {
                audio_sys_write(data->data_ptr, data->data_len);
            }
            break;
    }
}

static void audio_stream_task(void *pvParameters) {
    int32_t raw_buf[256]; 
    int16_t pcm_buf[128]; 

    while (1) {
        size_t bytes_read = audio_sys_read(raw_buf, sizeof(raw_buf));
        
        if (g_is_recording && bytes_read > 0 && client != NULL && esp_websocket_client_is_connected(client)) {
            int samples = bytes_read / 4; 
            int p_idx = 0;
            
            // 将 32-bit 立体声剥离并截断为 16-bit 单声道，符合 ASR 引擎标准
            for (int i = 0; i < samples; i += 2) {
                pcm_buf[p_idx++] = (int16_t)(raw_buf[i] >> 16); 
            }
            
            esp_websocket_client_send_bin(client, (const char*)pcm_buf, p_idx * sizeof(int16_t), portMAX_DELAY);
        } else {
            vTaskDelay(pdMS_TO_TICKS(10)); 
        }
    }
}

void ws_sys_init(void) {
    esp_websocket_client_config_t ws_cfg = {
        .uri = WS_SERVER_URI,
        .reconnect_timeout_ms = 5000,
        // [核心防断联补丁]：同步关闭 ESP32 心跳，匹配 Python 端的静默策略
        .network_timeout_ms = 10000, 
        .ping_interval_sec = 0,      
    };
    
    client = esp_websocket_client_init(&ws_cfg);
    esp_websocket_register_events(client, WEBSOCKET_EVENT_ANY, websocket_event_handler, (void *)client);
    esp_websocket_client_start(client);

    xTaskCreate(audio_stream_task, "ws_audio_stream", 4096, NULL, 5, NULL);
}
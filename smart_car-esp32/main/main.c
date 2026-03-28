#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "sdkconfig.h"
#include "tjc_screen.h"
#include "audio_sys.h"
#include "wifi_sys.h"
#include "http_sys.h"
#include "ws_sys.h"

static const char *TAG = "SYSTEM_MAIN";

void app_main(void)
{
    ESP_LOGI(TAG, "ESP32-S3 System Booting...");
    tjc_screen_init();
    audio_sys_init(); 
    wifi_sys_init();

    if(wifi_is_connected()) {
        ws_sys_init();
        app_server_start(); // [新增]：Wi-Fi 就绪后，启动 APP 局域网网关
    }

    while(1) {
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}
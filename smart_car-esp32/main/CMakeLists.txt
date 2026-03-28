# 修改后的版本：移除末尾的 esp_websocket_client，交给 yml 处理
idf_component_register(SRCS "main.c" "tjc_screen.c" "audio_sys.c" "wifi_sys.c" "http_sys.c" "ws_sys.c"
                       INCLUDE_DIRS "."
                       REQUIRES driver esp_driver_i2s esp_wifi nvs_flash esp_http_client esp_netif esp_event)
#include "http_sys.h"
#include <string.h>
#include "esp_http_client.h"
#include "esp_log.h"

static const char *TAG = "HTTP_SYS";

/**
 * @brief 广域网连通性与 DNS 解析探测
 * @note  向公网高可用节点发起 GET 请求，验证路由器是否具备外网访问权限
 */
void http_sys_wan_test(void) {
    ESP_LOGI(TAG, "Starting WAN connectivity test via HTTP GET...");

    // 配置 HTTP 客户端参数，目标为高可用节点 (不使用 HTTPS 以规避 TLS 证书时间戳校验)
    esp_http_client_config_t config = {
        .url = "http://www.baidu.com",
        .method = HTTP_METHOD_GET,
        .timeout_ms = 5000,
    };

    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == NULL) {
        ESP_LOGE(TAG, "Failed to initialize HTTP client");
        return;
    }

    // 执行阻塞式 HTTP 请求
    esp_err_t err = esp_http_client_perform(client);

    if (err == ESP_OK) {
        int status_code = esp_http_client_get_status_code(client);
        int64_t content_length = esp_http_client_get_content_length(client);
        
        ESP_LOGI(TAG, "WAN Test Success. HTTP Status = %d, Content Length = %lld bytes", 
                 status_code, content_length);
                 
        if (status_code == 200) {
            ESP_LOGI(TAG, "DNS Resolution and Internet Routing are fully operational.");
        } else {
            ESP_LOGW(TAG, "Server responded with abnormal status code: %d", status_code);
        }
    } else {
        ESP_LOGE(TAG, "WAN Test Failed. DNS or Routing Error: %s", esp_err_to_name(err));
    }

    // 释放客户端内存资源
    esp_http_client_cleanup(client);
}
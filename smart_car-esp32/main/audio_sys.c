#include "audio_sys.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "driver/i2s_std.h"
#include "esp_log.h"
#include "tjc_screen.h" 

static const char *TAG = "AUDIO_SYS";

#define I2S_RX_BCLK_PIN     41
#define I2S_RX_LRCK_PIN     42
#define I2S_RX_DATA_PIN     2

#define I2S_TX_BCLK_PIN     5
#define I2S_TX_LRCK_PIN     6
#define I2S_TX_DATA_PIN     7

#define SOFTWARE_GAIN       5.0f

static i2s_chan_handle_t rx_handle = NULL; 
static i2s_chan_handle_t tx_handle = NULL; 

void audio_sys_init(void) {
    // ================= 1. 初始化 TX (扬声器 MAX98357A) =================
    i2s_chan_config_t tx_chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_1, I2S_ROLE_MASTER);
    tx_chan_cfg.auto_clear = true; 
    
    // [核心防卡顿手术]：暴力扩建 DMA 硬件缓冲区，从 180ms 扩容至约 500ms
    tx_chan_cfg.dma_desc_num = 8;      // 描述符数量增加
    tx_chan_cfg.dma_frame_num = 1024;  // 每帧携带样本数大增
    
    ESP_ERROR_CHECK(i2s_new_channel(&tx_chan_cfg, &tx_handle, NULL));

    i2s_std_config_t tx_std_cfg = {
        .clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(16000), 
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = I2S_TX_BCLK_PIN,
            .ws   = I2S_TX_LRCK_PIN,
            .dout = I2S_TX_DATA_PIN,
            .din  = I2S_GPIO_UNUSED,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv   = false,
            },
        },
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(tx_handle, &tx_std_cfg));
    ESP_ERROR_CHECK(i2s_channel_enable(tx_handle));

    // ================= 2. 初始化 RX (麦克风 INMP441) =================
    i2s_chan_config_t rx_chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    ESP_ERROR_CHECK(i2s_new_channel(&rx_chan_cfg, NULL, &rx_handle));

    i2s_std_config_t rx_std_cfg = {
        .clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(16000),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = I2S_RX_BCLK_PIN,
            .ws   = I2S_RX_LRCK_PIN,
            .dout = I2S_GPIO_UNUSED,
            .din  = I2S_RX_DATA_PIN,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv   = false,
            },
        },
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(rx_handle, &rx_std_cfg));
    ESP_ERROR_CHECK(i2s_channel_enable(rx_handle));

    ESP_LOGI(TAG, "Audio Hardware Init. Extended DMA Buffer Active.");
}

void audio_sys_write(const void *buffer, size_t len) {
    if (tx_handle == NULL || len == 0) return;

    size_t mono_samples = len / 2; 
    size_t stereo_bytes = mono_samples * 2 * sizeof(int16_t);

    int16_t *stereo_buf = (int16_t *)malloc(stereo_bytes);
    if (stereo_buf == NULL) return;

    int16_t *raw_buf = (int16_t *)buffer;
    float vol_ratio = (float)g_sys_volume / 100.0f;
    float final_multiplier = vol_ratio * SOFTWARE_GAIN;

    for (size_t i = 0; i < mono_samples; i++) {
        int32_t amplified_val = (int32_t)(raw_buf[i] * final_multiplier);
        if (amplified_val > 32767)  amplified_val = 32767;
        if (amplified_val < -32768) amplified_val = -32768;

        int16_t final_val = (int16_t)amplified_val;
        stereo_buf[i * 2]     = final_val; 
        stereo_buf[i * 2 + 1] = final_val; 
    }

    size_t bytes_written = 0;
    // 这里的 portMAX_DELAY 将配合超大 DMA 缓存，对 Python 形成网络背压
    i2s_channel_write(tx_handle, stereo_buf, stereo_bytes, &bytes_written, portMAX_DELAY);
    free(stereo_buf); 
}

size_t audio_sys_read(void *buffer, size_t len) {
    if (rx_handle == NULL) return 0;
    size_t bytes_read = 0;
    i2s_channel_read(rx_handle, buffer, len, &bytes_read, pdMS_TO_TICKS(50));
    return bytes_read;
}
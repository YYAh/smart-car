#ifndef __TJC_SCREEN_H
#define __TJC_SCREEN_H

#include <stdint.h>

#define TJC_CMD_PAGE_AI         "page ai"
#define TJC_CMD_PAGE_SET_MAIN   "page setting_main"

typedef enum {
    TJC_EVT_NONE          = 0x00,
    TJC_EVT_AUTO_TEST     = 0xA0, 
    TJC_EVT_TEST_RADAR    = 0xB1, 
    TJC_EVT_TEST_MOTOR    = 0xB2, 
    TJC_EVT_TEST_TRACK    = 0xB3, 
    TJC_EVT_TEST_IMU      = 0xB4, 
    TJC_EVT_AI_JOKE       = 0xA1, 
    TJC_EVT_AI_WEATHER    = 0xA2, 
    TJC_EVT_AI_CHECK      = 0xA3, 
    TJC_EVT_RECORD_START  = 0xD1, 
    TJC_EVT_SLEEP_CHANGE  = 0xD2,
    TJC_EVT_MUSIC_PREV    = 0x61, 
    TJC_EVT_MUSIC_TOGGLE  = 0x62, 
    TJC_EVT_MUSIC_NEXT    = 0x63, 
    TJC_EVT_AUDIO_SYNC    = 0xC0,
    TJC_EVT_HMI_SYNC      = 0xD0,
    TJC_EVT_SYS_UPDATE    = 0xE1,
    TJC_EVT_SYS_RESET     = 0xE2,
    TJC_EVT_CAR_START     = 0xF1,
    TJC_EVT_CAR_STOP      = 0xF2
} tjc_event_t;

void tjc_screen_init(void);
void tjc_send_raw_cmd(const char* cmd);
void tjc_screen_jump_page(const char* page_cmd);

// [新增]：供全局调用的 STM32 底盘通信接口
void stm32_send_cmd(const char* cmd);

extern uint8_t g_sys_volume; 

#endif /* __TJC_SCREEN_H */
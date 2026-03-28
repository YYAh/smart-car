#ifndef __AUDIO_SYS_H
#define __AUDIO_SYS_H

#include <stdint.h>
#include <stddef.h>

void audio_sys_init(void);

// 供上层任务调用的非阻塞 PCM 读取接口
size_t audio_sys_read(void *buffer, size_t len);

// 供上层任务调用的下行 PCM 播放接口 (后续 TTS 用)
void audio_sys_write(const void *buffer, size_t len);

#endif /* __AUDIO_SYS_H */
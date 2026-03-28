import asyncio
import websockets
import dashscope
import traceback
import time
import os
import tempfile
import numpy as np
import soundfile as sf
import scipy.signal
from datetime import datetime
from http import HTTPStatus
from dashscope.audio.asr import Recognition, RecognitionCallback, RecognitionResult

ALIYUN_API_KEY = "sk-0ae8df005bd149deaa51cbfa9fb66181"
dashscope.api_key = ALIYUN_API_KEY
HOST = "0.0.0.0"
PORT = 8765

# ================= 全局系统状态与互斥锁 =================
active_ws = None           
ai_busy_lock = False       

# ================= 音乐播放器全局上下文 =================
music_playlist = []
music_idx = 0
music_is_playing = False
music_pcm_data = b''       
music_cursor = 0           

def load_local_playlist():
    global music_playlist
    if not os.path.exists("music"):
        os.makedirs("music")
    # 为了保证 soundfile 绝对稳定，只扫描 wav 格式
    music_playlist = [f for f in os.listdir("music") if f.lower().endswith('.wav')]
    print(f"[流媒体] 扫描到本地曲库: {len(music_playlist)} 首 (.wav)")

def load_song_to_memory(idx):
    global music_pcm_data, music_cursor, music_playlist
    if not music_playlist:
        return "播放列表为空"
    
    filename = music_playlist[idx]
    filepath = os.path.join("music", filename)
    print(f"[流媒体] 正在使用 SciPy 引擎解码重采样: {filename} ...")
    
    try:
        # 1. 纯净读取音频浮点矩阵
        data, samplerate = sf.read(filepath, dtype='float32')
        
        # 2. 立体声转单声道 (矩阵均值降维)
        if len(data.shape) > 1:
            data = data.mean(axis=1)
            
        # 3. 强制重采样对齐 16000Hz 硬件 I2S 时钟
        target_sr = 16000
        if samplerate != target_sr:
            num_samples = int(len(data) * target_sr / samplerate)
            data = scipy.signal.resample(data, num_samples)
            
        # 4. 幅度钳位与 16-bit 整型映射
        data = np.clip(data, -1.0, 1.0)
        data_int16 = (data * 32767).astype(np.int16)
        
        # 5. 压入二进制字节流池
        music_pcm_data = data_int16.tobytes()
        music_cursor = 0
        
        print(f"[流媒体] 载入内存完毕，PCM 大小: {len(music_pcm_data)} Bytes")
        return filename
    except Exception as e:
        print(f"[流媒体] 致命解码失败: {e}")
        traceback.print_exc()
        return "解码失败"

async def play_music_control(cmd):
    global music_idx, music_is_playing, active_ws, music_playlist
    if not music_playlist:
        load_local_playlist()
        if not music_playlist:
            if active_ws: await active_ws.send('CMD_UI_TXT:music.t0.txt="[曲库为空,需WAV]"')
            return

    if cmd == "TOGGLE":
        if not music_is_playing and len(music_pcm_data) == 0:
            song_name = load_song_to_memory(music_idx)
            if active_ws: await active_ws.send(f'CMD_UI_TXT:music.t0.txt="{song_name}"')
        
        music_is_playing = not music_is_playing
        print(f"[流媒体] 播放状态切换: {'播放' if music_is_playing else '暂停'}")
        if active_ws: 
            state_str = "播放中" if music_is_playing else "已暂停"
            await active_ws.send(f'CMD_UI_TXT:music.t0.txt="{state_str}"')

    elif cmd == "PREV":
        music_idx = (music_idx - 1) % len(music_playlist)
        song_name = load_song_to_memory(music_idx)
        music_is_playing = True
        if active_ws: await active_ws.send(f'CMD_UI_TXT:music.t0.txt="{song_name}"')

    elif cmd == "NEXT":
        music_idx = (music_idx + 1) % len(music_playlist)
        song_name = load_song_to_memory(music_idx)
        music_is_playing = True
        if active_ws: await active_ws.send(f'CMD_UI_TXT:music.t0.txt="{song_name}"')

# 独立守护协程：模拟 DMA 硬件节拍向下游注水推流
# 独立守护协程：音乐推流超频机制
async def music_streaming_task():
    global music_cursor, music_is_playing, ai_busy_lock, active_ws, music_pcm_data
    # 每次提取 100ms 的帧 (3200 Bytes)
    chunk_size = 3200 
    
    while True:
        if music_is_playing and not ai_busy_lock and active_ws and len(music_pcm_data) > 0:
            if music_cursor < len(music_pcm_data):
                chunk = music_pcm_data[music_cursor : music_cursor + chunk_size]
                music_cursor += chunk_size
                try:
                    await active_ws.send(chunk)
                except:
                    pass
                # [核心抗抖动手术]：数据量是 100ms 的量，但我们只睡 80ms。
                # 让推送速度 > 播放速度，用多余的数据去塞满 ESP32 新建的超级 DMA 缓存！
                await asyncio.sleep(0.08)
            else:
                await play_music_control("NEXT")
        else:
            await asyncio.sleep(0.1)

# ================= ASR、LLM、TTS 模块 =================
class ASRCallback(RecognitionCallback):
    def __init__(self):
        self.final_text = ""
    def on_event(self, result: RecognitionResult):
        sentences = result.get_sentence()
        if isinstance(sentences, list):
            self.final_text = "".join([s.get('text', '') for s in sentences])
        elif isinstance(sentences, dict):
            self.final_text = sentences.get('text', '')
    def on_error(self, message):
        print(f"[ASR 报错] {message}")

def run_asr_sync(pcm_bytes):
    print(f"[ASR] 音频就绪，启动流式转写...")
    callback = ASRCallback()
    try:
        recognizer = Recognition(model='paraformer-realtime-v1', format='pcm', sample_rate=16000, callback=callback)
        recognizer.start()
        chunk_size = 3200 
        for i in range(0, len(pcm_bytes), chunk_size):
            recognizer.send_audio_frame(pcm_bytes[i:i+chunk_size])
            time.sleep(0.01)
        recognizer.stop() 
        print(f"[ASR] 识别结果: {callback.final_text}")
        return callback.final_text
    except Exception as e:
        return ""

def call_llm_sync(text):
    current_time = datetime.now().strftime("%Y-%m-%d %H:%M:%S")
    messages = [
        {"role": "system", "content": f"你是一个搭载在单片机上的智能硬件中枢小智。当前时间是 {current_time}。回答请口语化、极度简短，30个字以内。"},
        {"role": "user", "content": text}
    ]
    try:
        resp = dashscope.Generation.call(model="qwen-plus", messages=messages, result_format='message', temperature=0.85)
        if resp.status_code == HTTPStatus.OK:
            return resp.output.choices[0]['message']['content']
        return "大脑接口异常"
    except:
        return "大脑连接异常"

def run_tts_sync(text):
    try:
        res = dashscope.audio.tts.SpeechSynthesizer.call(model='sambert-zhiqi-v1', text=text, sample_rate=16000, format='pcm')
        return res.get_audio_data()
    except:
        return None

# 大模型流媒体管线：TTS 推流超频机制
async def process_text_pipeline(websocket, user_text):
    global ai_busy_lock
    ai_busy_lock = True 
    try:
        await websocket.send(f"CMD_UI_TXT:ai.t0.txt=\"用户: {user_text}\"")
        ai_reply = await asyncio.to_thread(call_llm_sync, user_text)
        await websocket.send(f"CMD_UI_TXT:ai.t0.txt=\"小智: {ai_reply}\"")
        tts_pcm_bytes = await asyncio.to_thread(run_tts_sync, ai_reply)

        if tts_pcm_bytes:
            # TTS 同样采用 3200 Bytes (100ms) + 80ms 休眠的背压算法
            chunk_size = 3200
            for i in range(0, len(tts_pcm_bytes), chunk_size):
                await websocket.send(tts_pcm_bytes[i:i+chunk_size])
                await asyncio.sleep(0.08) 
            await websocket.send(b'\x00' * 8192) 
    except Exception as e:
        traceback.print_exc()
    finally:
        ai_busy_lock = False
# ================= 协议处理引擎 =================
async def protocol_handler(websocket):
    global active_ws, ai_busy_lock
    active_ws = websocket
    client_ip = websocket.remote_address[0]
    print(f"\n[握手] 接受来自终端 {client_ip} 的连接")
    
    audio_buffer = bytearray()
    is_recording = False
    load_local_playlist() 

    try:
        async for message in websocket:
            if isinstance(message, str):
                if message.startswith("TXT:"):
                    asyncio.create_task(process_text_pipeline(websocket, message[4:]))
                elif message == "CMD:REC_START":
                    ai_busy_lock = True 
                    audio_buffer.clear()
                    is_recording = True
                elif message == "CMD:REC_STOP":
                    is_recording = False
                    if len(audio_buffer) > 0:
                        text = await asyncio.to_thread(run_asr_sync, audio_buffer)
                        if text:
                            asyncio.create_task(process_text_pipeline(websocket, text))
                        else:
                            await websocket.send("CMD_UI_TXT:ai.t0.txt=\"[未听清，请重试]\"")
                            ai_busy_lock = False 
                    else:
                        ai_busy_lock = False

                elif message.startswith("CMD:MUSIC_"):
                    cmd = message.split("_")[1]
                    asyncio.create_task(play_music_control(cmd))

            elif isinstance(message, bytes):
                if is_recording:
                    audio_buffer.extend(message)

    except websockets.exceptions.ConnectionClosed as e:
        print(f"[断开] 终端断开 (Code: {e.code})")
        active_ws = None
    except Exception as e:
        print(f"[严重异常] 协议管线崩溃: {e}")
        traceback.print_exc()
        active_ws = None

async def main():
    print(f"==================================================")
    print(f"  AI 小智边缘网关 (V8.9.1 防幽灵阻断修复版) 就绪")
    print(f"==================================================")
    
    asyncio.create_task(music_streaming_task())
    
    # [绝对核心修复]：恢复防幽灵阻断补丁，彻底禁用底层 Ping 心跳，防止防火墙暴力切断
    async with websockets.serve(protocol_handler, HOST, PORT, ping_interval=None, ping_timeout=None):
        await asyncio.Future()

if __name__ == "__main__":
    asyncio.run(main())
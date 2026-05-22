#pragma once

#include <Windows.h>
#include <mmsystem.h>

class WaveOut
{
public:
    WaveOut(PWAVEFORMATEX pWaveformat, int buf_ms = 80, int num_buffers = 4);
    ~WaveOut();

    // 初始化并打开音频设备
    // 返回: true 成功, false 失败
    bool Start();

    // 播放音频数据
    // buf: 音频数据缓冲区
    // nSize: 数据长度 (字节数)
    // 返回: true 成功, false 无可用缓冲区
    bool PlayAudio(char* buf, unsigned int nSize);

    // 停止播放并清理资源
    void Stop();

private:
    char** m_buffers;            // 缓冲区数组
    int m_numBuffers;            // 缓冲区数量
    int m_bufferSize;            // 每个缓冲区大小
    
    bool m_bDevOpen;
    HWAVEOUT m_hWaveOut;
    WAVEHDR* m_waveHeaders;
    WAVEFORMATEX m_Waveformat;

    // 准备缓冲区
    bool PrepareBuffer(int index);
    
    // 清理缓冲区
    void CleanupBuffer(int index);
    
    // 清理所有资源
    void Cleanup();
};

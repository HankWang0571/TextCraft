#include "WaveOut.h"
#include <stdio.h>
#pragma comment(lib,"winmm.lib")


WaveOut::WaveOut(PWAVEFORMATEX pWaveformat, int buf_ms, int num_buffers) :
    m_numBuffers(num_buffers),
    m_bufferSize(0),
    m_bDevOpen(false),
    m_hWaveOut(0),
    m_buffers(nullptr),
    m_waveHeaders(nullptr)
{
    // 初始化音频格式
    memcpy(&m_Waveformat, pWaveformat, sizeof(WAVEFORMATEX));
    m_Waveformat.nBlockAlign = (m_Waveformat.wBitsPerSample * m_Waveformat.nChannels) >> 3;
    m_Waveformat.nAvgBytesPerSec = m_Waveformat.nBlockAlign * m_Waveformat.nSamplesPerSec;
    m_Waveformat.cbSize = 0;

    // 计算缓冲区大小
    m_bufferSize = buf_ms * m_Waveformat.nSamplesPerSec * m_Waveformat.nBlockAlign / 1000;
    if (m_bufferSize <= 0) {
        m_bufferSize = 4096;  // 默认大小
    }

    // 分配缓冲区数组
    m_buffers = new char*[m_numBuffers];
    for (int i = 0; i < m_numBuffers; i++) {
        m_buffers[i] = new char[m_bufferSize];
    }

    // 分配 WAVEHDR 数组
    m_waveHeaders = new WAVEHDR[m_numBuffers];
    memset(m_waveHeaders, 0, m_numBuffers * sizeof(WAVEHDR));

    // 初始化 WAVEHDR
    for (int i = 0; i < m_numBuffers; i++) {
        m_waveHeaders[i].lpData = m_buffers[i];
        m_waveHeaders[i].dwBufferLength = m_bufferSize;
        m_waveHeaders[i].dwFlags = 0;
    }
}

WaveOut::~WaveOut()
{
    Stop();
    
    // 清理资源
    if (m_buffers) {
        for (int i = 0; i < m_numBuffers; i++) {
            if (m_buffers[i]) {
                delete[] m_buffers[i];
            }
        }
        delete[] m_buffers;
        m_buffers = nullptr;
    }

    if (m_waveHeaders) {
        delete[] m_waveHeaders;
        m_waveHeaders = nullptr;
    }
}

bool WaveOut::Start()
{
    if (m_bDevOpen) {
        return true;  // 已经打开
    }

    // 打开音频设备
    MMRESULT mRet = waveOutOpen(&m_hWaveOut, WAVE_MAPPER, &m_Waveformat, 0, 0, CALLBACK_NULL);
    if (mRet != MMSYSERR_NOERROR) {
        return false;
    }

    m_bDevOpen = true;
    return true;
}

bool WaveOut::PlayAudio(char* in_buf, unsigned int in_size)
{
    if (!m_bDevOpen || in_size == 0) {
        return false;
    }

    if (in_size > (unsigned int)m_bufferSize) {
        return false;  // 数据太大
    }

    // 查找空闲缓冲区（检查 WHDR_DONE 标志）
    int freeBuffer = -1;
    for (int i = 0; i < m_numBuffers; i++) {
        // 检查缓冲区是否空闲（WHDR_DONE 表示播放完成）
        if (m_waveHeaders[i].dwFlags & WHDR_DONE || m_waveHeaders[i].dwFlags == 0) {
            freeBuffer = i;
            break;
        }
    }

    // 如果没有空闲缓冲区，直接返回 false
    if (freeBuffer < 0) {
        //printf("!!!!no free buffer\n");
        return false;
    }
    //printf("use buffer %d\n", freeBuffer);

    // 如果缓冲区已准备，先 unprepare
    if (m_waveHeaders[freeBuffer].dwFlags & WHDR_PREPARED) {
        waveOutUnprepareHeader(m_hWaveOut, &m_waveHeaders[freeBuffer], sizeof(WAVEHDR));
    }

    // 复制数据到缓冲区
    memcpy(m_buffers[freeBuffer], in_buf, in_size);

    // 更新缓冲区长度
    m_waveHeaders[freeBuffer].dwBufferLength = in_size;
    m_waveHeaders[freeBuffer].dwFlags = 0;

    // 准备缓冲区
    MMRESULT res = waveOutPrepareHeader(m_hWaveOut, &m_waveHeaders[freeBuffer], sizeof(WAVEHDR));
    if (res != MMSYSERR_NOERROR) {
        return false;
    }

    // 播放
    res = waveOutWrite(m_hWaveOut, &m_waveHeaders[freeBuffer], sizeof(WAVEHDR));
    if (res != MMSYSERR_NOERROR) {
        waveOutUnprepareHeader(m_hWaveOut, &m_waveHeaders[freeBuffer], sizeof(WAVEHDR));
        return false;
    }

    return true;
}

void WaveOut::Stop()
{
    if (!m_bDevOpen) {
        return;
    }

    // 重置设备
    waveOutReset(m_hWaveOut);

    // 等待所有缓冲区播放完成（检查 WHDR_DONE 标志）
    /*for (int i = 0; i < m_numBuffers; i++) {
        while (!(m_waveHeaders[i].dwFlags & WHDR_DONE)) {
            Sleep(1);
        }
    }*/

    // 清理所有缓冲区（unprepare）
    for (int i = 0; i < m_numBuffers; i++) {
        if (m_waveHeaders[i].dwFlags & WHDR_PREPARED) {
            waveOutUnprepareHeader(m_hWaveOut, &m_waveHeaders[i], sizeof(WAVEHDR));
        }
    }

    m_bDevOpen = false;
}

bool WaveOut::PrepareBuffer(int index)
{
    if (index < 0 || index >= m_numBuffers) {
        return false;
    }

    MMRESULT res = waveOutPrepareHeader(m_hWaveOut, &m_waveHeaders[index], sizeof(WAVEHDR));
    return (res == MMSYSERR_NOERROR);
}

void WaveOut::CleanupBuffer(int index)
{
    if (index < 0 || index >= m_numBuffers) {
        return;
    }

    // unprepare 缓冲区
    if (m_waveHeaders[index].dwFlags & WHDR_PREPARED) {
        waveOutUnprepareHeader(m_hWaveOut, &m_waveHeaders[index], sizeof(WAVEHDR));
    }
}

void WaveOut::Cleanup()
{
    // 清理所有缓冲区（unprepare）
    for (int i = 0; i < m_numBuffers; i++) {
        if (m_waveHeaders[i].dwFlags & WHDR_PREPARED) {
            waveOutUnprepareHeader(m_hWaveOut, &m_waveHeaders[i], sizeof(WAVEHDR));
        }
    }

    if (m_hWaveOut) {
        waveOutClose(m_hWaveOut);
        m_hWaveOut = 0;
    }
}

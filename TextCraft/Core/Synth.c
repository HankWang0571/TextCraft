#include "Synth.h"
#include "Chiptune/sfxr_soundeffects.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdio.h>
#include <math.h>

// 音效节点结构
typedef struct SfxNode {
    sfxr_Model model;            // 音效模型
    sfxr_Data data;              // 音效数据
    int active;                  // 是否激活
} SfxNode;

#define MAX_SFX_NODE 8

// 音效管理器
typedef struct {
    SfxNode nodes[MAX_SFX_NODE]; // 节点池，第一个总是给背景音乐使用
    float* synth_buffer;         // 合成缓冲区 (float格式)
    uint8_t* pcm_buffer;         // PCM输出缓冲区 (8bit格式)
    int buffer_size;             // 缓冲区大小（样本数）
    int64_t last_clock;          // 上次调用的时钟
} SfxManager;

// 全局管理器
static SfxManager g_sfx = {0};

// 采样率常量
#define SAMPLE_RATE 44100
#define SAMPLES_BUFFER_LEN ((SAMPLE_RATE * 20) / 1000)  // 20ms

// 将归一化的 frequency.baseHz 转换为真实频率 (Hz)
// baseHz 范围: 0.0 ~ 1.0
// 输出范围，3.53 ~ 3531.53 Hz
/*static float baseHzToFrequency(float baseHz)
{
    float period = 100.0f / (baseHz * baseHz + 0.001f);
    return 8 * SAMPLE_RATE / period;
}*/

// 将真实频率 (Hz) 转换为归一化的 frequency.baseHz
static float frequencyToBaseHz(float frequency)
{
    if (frequency <= 0.0f) {
        return 0.5f;  // 默认值
    }
    float period = 8 * SAMPLE_RATE / frequency;
    return sqrtf((100.0f / period) - 0.001f);
}

// MIDI 音符到频率的转换
// MIDI 音符编号: 0-127
// A4 (中央C上方的A) = 69, 频率 440Hz
// 频率公式: frequency = 440 * 2^((note - 69) / 12)
static float midiNoteToFrequency(int note)
{
    if (note < 0 || note > 127) {
        return 440.0f;  // 默认返回 A4
    }
    return 440.0f * powf(2.0f, (note - 69) / 12.0f);
}

#define rnd(n) (rand()%(n+1))
static float frnd(float range)
{
    return (float)rnd(10000) / 10000 * range;
}

static int initBgmNodeSettings();

// 初始化音效管理器
int sfxrInit() {
    if (g_sfx.synth_buffer != NULL) {
        // 已经初始化，直接返回
        return 0;
    }

    // 初始化空闲节点列表
    for (int i = 0; i < MAX_SFX_NODE; i++) {
        g_sfx.nodes[i].active = (i == 0);
        g_sfx.nodes[i].data.model = NULL;
    }

    g_sfx.last_clock = 0;

    initBgmNodeSettings();

    // 分配缓冲区（最大20ms的音频数据）
    g_sfx.buffer_size = SAMPLES_BUFFER_LEN;
    g_sfx.synth_buffer = (float*)malloc(g_sfx.buffer_size * sizeof(float));
    g_sfx.pcm_buffer = (uint8_t*)malloc(g_sfx.buffer_size * sizeof(uint8_t));
    
    if (g_sfx.synth_buffer == NULL || g_sfx.pcm_buffer == NULL) {
        if (g_sfx.synth_buffer) free(g_sfx.synth_buffer);
        if (g_sfx.pcm_buffer) free(g_sfx.pcm_buffer);
        return -1;
    }

    return 0;
}

// 从空闲列表分配节点
static SfxNode* allocNode() {
    for (int i = 0; i < MAX_SFX_NODE; i++)
    {
        if (!g_sfx.nodes[i].active) {
            g_sfx.nodes[i].active = 1;
            return &g_sfx.nodes[i];
		}
    }

    return NULL;
}

int sfxrKickMutate(sfxr_Settings* s, float mutate) {
    if (s == NULL)
    {
        return -1;
    }
    if (g_sfx.synth_buffer == NULL) {
        return -1;
    }

    SfxNode* node = allocNode();
    if (node == NULL) {
        return -1;
    }

    // 初始化模型和数据
    if (sfxr_ModelInit(&node->model, s) != 0) {
        return -1;
    }

    if (sfxr_DataInit(&node->data, &node->model) != 0) {
        return -1;
    }

    if(mutate != 0.0f) {
        float new_freq = s->frequency.baseHz + mutate;
        if(new_freq > 1.0f) {
            new_freq = 1.0f;
		}
        if (new_freq < 0.0f) {
            new_freq = 0.0f;
        }
		sfxr_ChangeFrequency(&node->data, new_freq);
	}

    return 0;
}

int sfxrKick(struct sfrx_Settings* s)
{
    return  sfxrKickMutate(s, 0);
}

// 合成运算缓冲区
#define SYNTH_CHUN_SIZE 1024
static float synth_chunk_buffer[SYNTH_CHUN_SIZE];

// 合成所有激活的音效到缓冲区
static int synthesizeBuffer(float* buffer, int max_samples) {
    if (buffer == NULL || max_samples <= 0) {
        return 0;
    }

    // 初始化缓冲区为0
    memset(buffer, 0, max_samples * sizeof(float));

    int total_samples = 0;

    for (int i = 0; i < MAX_SFX_NODE; i++)
    {
        SfxNode* current = &g_sfx.nodes[i];
        if (current->active) {
            // 计算当前音效剩余的样本数
            int remaining = sfxr_ComputeRemainingSamples(&current->data);
            
            if (remaining > 0) {
                // 限制样本数
                int samples_to_gen = (remaining < max_samples) ? remaining : max_samples;
                
                // 生成样本
                int generated = 0;
                
                while (generated < samples_to_gen) {
                    int chunk_size = (samples_to_gen - generated > SYNTH_CHUN_SIZE) ? SYNTH_CHUN_SIZE : (samples_to_gen - generated);
                    int result = sfxr_DataSynthSample(&current->data, chunk_size, synth_chunk_buffer);
                    
                    if (result <= 0) {
                        break;
                    }
                    
                    // 合成到主缓冲区
                    for (int i = 0; i < result; i++) {
                        buffer[generated + i] += synth_chunk_buffer[i];
                    }
                    
                    generated += result;
                }
                
                if (generated > total_samples) {
                    total_samples = generated;
                }
            } else if(i > 0){
                // 音效播放完毕，标记为非激活
                current->active = 0;
            }
        }
    }

    return total_samples;
}

// 获取音频缓冲区
void sfxrGetBuffer(int64_t clock, uint8_t* pcm, int* length) {
    if (pcm == NULL || length == NULL) {
        return;
    }

    int max_length = *length;
    *length = 0;

	if (g_sfx.synth_buffer == NULL) {
		return;
	}

    
    // 计算需要生成的样本数
    int samples_to_gen = (int)((clock - g_sfx.last_clock) * SAMPLE_RATE / 1000);
    if (samples_to_gen > max_length) {
        samples_to_gen = max_length;
    }
    if (samples_to_gen > g_sfx.buffer_size)
    {
        samples_to_gen = g_sfx.buffer_size;
    }

    // 更新时钟
    g_sfx.last_clock = clock;
    
    // 合成所有激活的音效
    int generated = synthesizeBuffer(g_sfx.synth_buffer, samples_to_gen);

    if (generated > 0) {
        // 转换为8bit PCM
        for (int i = 0; i < generated; i++) {
            float sample = g_sfx.synth_buffer[i];
            // 限制在-1.0到1.0之间
            if (sample > 1.0f) sample = 1.0f;
            if (sample < -1.0f) sample = -1.0f;
            // 转换为8bit无符号整数 (0-255)
            pcm[i] = (uint8_t)((sample * 127.0f) + 128.0f);
        }
        
        *length = generated;
    }
}

int sfxrExplosion(float strength) {
	sfxr_Settings settings;
	sfxr_Settings* s = &settings;

    if (strength < 0.1f)
    {
        strength = 0.1f;
    }
    else if (strength > 0.7f)
    {
        strength = 0.7f;
    }

	sfxr_Init(s);

	s->wave_type = sfxr_Noise;
	s->frequency.baseHz = 0.06f;

	s->envelope.attackSec = 0.0f;
	s->envelope.sustainSec = strength;
	s->envelope.decaySec = 0.44f;
	s->envelope.punchPercent = 0.76f;

	s->flanger.offsetMs_sec = 0.46f;
	s->flanger.sweepMs_sec2 = -0.015f;

	s->vibrato.strengthPercent = 0.66f;
	s->vibrato.speedHz = 0.01f;

	return sfxrKick(s);
}

int sfxrHit(int type) {
    sfxr_Settings settings;
    sfxr_Settings* s = &settings;

    sfxr_Init(s);

    s->volume = 0.3f;
    s->duty.cyclePercent = 0.1f;

    s->frequency.baseHz = 0.4f;
    s->frequency.slideOctaves_s = -0.5f;

    s->envelope.attackSec = 0.0f;
    s->envelope.sustainSec = 0.1f;
    s->envelope.decaySec = 0.1f;

    s->highPassFilter.cutoffFrequencyHz = 0.6f;

    return sfxrKick(s);
}

// 初始化背景音乐设置
static int initBgmNodeSettings() {
    sfxr_Settings settings;
    sfxr_Settings* s = &settings;
    sfxr_Init(s);

    // 电吉他音色：使用方波或锯齿波
	s->volume = 0.1f;
    s->wave_type = sfxr_Sawtooth;

    s->frequency.baseHz = 0;            // 默认不播放

    // 电吉他包络：快速起音，长持续
    s->envelope.attackSec = 0.01f;     // 极快起音
    s->envelope.sustainSec = BEAT2 / 1000.f;     // 长持续（连续播放）
    s->envelope.decaySec = 0.01f;        // 短衰减
    s->envelope.punchPercent = 0.1f;    // 轻微鼓点感

    // 高通滤波器：去除低频
    s->highPassFilter.cutoffFrequencyHz = 0.1f;

    // 低通滤波器：让音色更柔和
    s->lowPassFilter.cutoffFrequencyHz = 0.6f;
    s->lowPassFilter.resonancePercent = 0.2f;

    // 轻微颤音
    s->vibrato.strengthPercent = 0.02f;
    s->vibrato.speedHz = 0.4f;

    if (sfxr_ModelInit(&g_sfx.nodes[0].model, s) != 0) {
        return -1;
    }

    if (sfxr_DataInit(&g_sfx.nodes[0].data, &g_sfx.nodes[0].model) != 0) {
        return -1;
    }
}

int sfxrNote(int note)
{
    // 如果 note == 0，停止连续播放
    if (note == 0) {
        sfxr_ChangeFrequency(&g_sfx.nodes[0].data, 0.0f);
        return 0;
    }

    // 将 MIDI 音符转换为频率，再转换为 baseHz
    float frequency = midiNoteToFrequency(note);
    float baseHz = frequencyToBaseHz(frequency);
    sfxr_ChangeFrequency(&g_sfx.nodes[0].data, baseHz);

    return 0;
}

struct BgmPlayer
{
    int mute;
    uint8_t* data;
    int length;
    int loop;
    int offset;
    int playing;
    uint64_t timer;
};

static struct BgmPlayer bgmPlayer;

void sfxrPlayBgm(uint8_t* data, int length, int loop)
{
    bgmPlayer.data = data;
    bgmPlayer.length = length;
    bgmPlayer.loop = loop;
    bgmPlayer.offset = 0;
    bgmPlayer.timer = 0;
    bgmPlayer.playing = bgmPlayer.data && bgmPlayer.length;
}

void sfxrStopBgm()
{
    bgmPlayer.playing = 0;
}

void sfxrEnableBgm(int flag)
{
	bgmPlayer.mute = !flag;
}

int sfxrIsPlaying()
{
    return bgmPlayer.playing;
}

void sfxrLoop(uint64_t clock)
{
    if (!bgmPlayer.playing)
    {
        return;
    }

    if (clock < bgmPlayer.timer)
    {
        return;
    }

    bgmPlayer.timer = ROUNDBEAT(clock + BEAT);
    if (bgmPlayer.offset == 0 && bgmPlayer.timer % BEAT2 != BEAT) // 向BEAT2同步
    {
        bgmPlayer.timer += BEAT;
    }

    if ( bgmPlayer.offset < bgmPlayer.length)
    {
        if(bgmPlayer.data[bgmPlayer.offset] != 1 && !bgmPlayer.mute) // 1表示保持上一个音符
        {
            sfxrNote(bgmPlayer.data[bgmPlayer.offset]);
        }

        bgmPlayer.offset++;
        if (bgmPlayer.offset == bgmPlayer.length)
        {
            if (bgmPlayer.loop)
            {
                bgmPlayer.offset = 0;
            }
            else
            {
                bgmPlayer.playing = 0;
            }
        }
    }
}
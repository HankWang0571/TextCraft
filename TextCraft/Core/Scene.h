#ifndef _CORE_SCENE_H_
#define _CORE_SCENE_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#pragma pack(push, 1)
typedef struct
{
	unsigned char r;
	unsigned char g;
	unsigned char b;
} RichTextColor;
#pragma pack(pop)

#pragma pack(push, 1)
typedef struct RichTextChar
{
	unsigned char c;
	unsigned char i;
} RichTextChar;
#pragma pack(pop)

enum TouchFlags
{
	touchUp = 0x01,
	touchDown = 0x02,
	touchMove = 0x04,
	touchScreen = 0x8
};

/// <summary>
/// 场景初始化
/// </summary>
/// <param name="levelData">游戏关卡BIN数据</param>
/// <param name="clock">毫秒时钟</param>
/// <param name="width">场景宽度，字符个数为单位</param>
/// <param name="height">场景高度，字符行数为单位</param>
/// <param name="depth"></param> 场景深度，决定远景物体的移动速度，数值越大越慢
/// <param name="colorTable">传出参数，颜色表指针</param>
/// <param name="colorCount">传出参数，颜色个数</param>
void initScene(const void * levelData, int64_t clock, int width, int height, int depth, RichTextColor** colorTable, int *colorCount);

/// <summary>
/// 重启游戏
/// </summary>
/// <param name="clock">毫秒时钟</param>
void restartScene(int64_t clock);

/// <summary>
/// 场景更新，需要定时调用
/// </summary>
/// <param name="clock">毫秒时钟</param>
/// <param name="x">移动目标位置x坐标，字符为单位</param>
/// <param name="y">移动目标位置y坐标，字符为单位</param>
/// <param name="flags">触摸屏操作严密，TouchFlags</param>
/// <param name="pcm"></param> 传出参数，音频pcm数据缓冲区指针，缓冲区大小必须足够放下一帧画面内产生的音频数据
/// <param name="pcmLen"></param> 传入pcm数据接收缓冲区长度，传出实际长度
/// <param name="button"></param> 内部解析出按钮事件，传递给外部，1-重启游戏
/// <param name="state">传输参数，游戏状态0-正在进行，!0-游戏结束</param>
/// <returns></returns>
RichTextChar* updateScene(int64_t clock, int x, int y, int flags, uint8_t* pcm, int* pcmLen, int* button, int* state);

#ifdef __cplusplus
}
#endif

#endif //_CORE_SCENE_H_

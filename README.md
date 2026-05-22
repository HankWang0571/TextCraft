# Global
开发环境：Visual Studio Community 2022 

# LevelEditor
关卡编辑器工程。可以编辑每一关的飞机，子弹的形状和数值，以及音效，BGM等，还有游戏背景显示的ASCII艺术画。

## 使用说明
- 在TextCraft工程中有LevelEditor.exe，双击打开即可使用
- Open 打开关卡RTF文件
- Save 修改之后保持RTF文件，同时输出游戏数据BIN文件
- Text Color 修改选中文本的颜色

# TextCraft
能在Windows运行的游戏工程，其中Core文件夹是可以移植的核心代码

## 移植系统需求
- 如果需要比较流畅的效果，需要使用2D图形加速来显示文本
- CPU主频100Mhz以上
- 不小于128kB RAM
- 用到了float类型
- 用到了malloc, free内存管理
- 用到了sqrtf, powf, sinf, cosf等数学函数
- 字库需要支持ASCII 32 ~ 126,  ASCII 扩展175(¯上划线)

## 参考资料
- Chiptune版本
https://github.com/pdJeeves/Chiptune-Sample-Library.git

- MIDI BGM来源
https://opengameart.org/

- 在线MIDI编辑，工具中选择编辑器
https://miditoolbox.com/zh

- SFXR音效生成
https://www.bfxr.net/
https://sfxr.me/

## SFXR参数解析
|参数名称|个人理解|
|--------|----|
|wave_type|波形类型，方波效果最丰富，加上滤波器和占空比控制，音色比较特别；正弦波最圆润|
|envelope.sustainSec|保持时间|
|envelope.decaySec|淡出时间|
|envelope.punchPercent|保持时间内的音量突出的程度，0是平的，1呈三角形|
|frequency.baseHz|频率参数|
|frequency.slideOctaves_s|变调效果，设置的是放大或者缩小比例，指数叠加|
|arpeggiation.frequencySemitones|琶音效果，连续两个音之间的频率差。合成器音色一般取0.5或者2，效果最好。|
|arpeggiation.speedSec|琶音切换时间，实际效果还取决于envelop的时间参数|
|flanger.offsetMs_sec|飘忽效果，通过给自己加轻微的延迟再合成，有点窄巷放鞭炮回音的感觉。与主频关系比较大，需要匹配。|
|vibrato.strengthPercent|颤音/揉弦效果，颤音变化强度，频率和幅度同时变化，类似AM&FM|
|vibrato.speedHz|颤音变化的频率，包络的频率|


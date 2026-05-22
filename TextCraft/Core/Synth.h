#ifndef _CORE_SFXR_H_
#define _CORE_SFXR_H_

#include <stdint.h>

#define BEAT 200
#define BEAT2 400
#define BEAT4 800
#define ROUNDBEAT(x) ((x) / BEAT * BEAT)
#define ROUNDBEAT2(x) ((x) / BEAT2 * BEAT2)
#define ROUNDBEAT4(x) ((x) / BEAT4 * BEAT4)

#ifdef __cplusplus
extern "C" {
#endif

int sfxrInit();
int sfxrKickMutate(struct sfrx_Settings* s, float mutate);
int sfxrKick(struct sfrx_Settings * s);
void sfxrPlayBgm(uint8_t* bgm, int bgmLength, int loop);
void sfxrEnableBgm(int flag);
void sfxrStopBgm();
int sfxrIsPlaying();
void sfxrLoop(uint64_t clock);
int sfxrExplosion(float strength);
int sfxrHit(int type);
int sfxrNote(int note);
void sfxrGetBuffer(int64_t clock, uint8_t* pcm, int* length);

#ifdef __cplusplus
}
#endif

#endif // _CORE_SFXR_H_
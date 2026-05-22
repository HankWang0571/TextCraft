#ifndef _CORE_GAME_OBJECT_H_
#define _CORE_GAME_OBJECT_H_

#include <stdint.h>
#include <stdbool.h>

#define PI 3.14159265f

typedef struct
{
	float x;
	float y;
	int w;
	int h;
} Rect;

typedef struct
{
	int x;
	int y;
} Position;

typedef struct
{
	int colorCount;
	int stringTableSize;
	int attributeCount;
	int modelCount;
	int imageCount;
} LevelFileHeader;

typedef struct
{
	int keyEntry;
	int value;
} LevelModelAttribute;

typedef struct
{
	int nameEntry;
	int attriEntry;
	int attriCount;
	int imageEntry;
	int imageCount;
} LevelModelHeader;

typedef struct
{
	int start;
	int end;
	int w;
	int h;
	RichTextChar* text;
} LevelImageHeader;

typedef struct
{
	const char* name;
	LevelModelAttribute* attrs;
	int attrCount;
	LevelImageHeader* images;
	int imageCount;
	int imageIndex;
	int64_t timer;
	int w;
	int h;
	int sfxrMode;
	struct sfxr_Settings* sfxrSettings;
	uint8_t* bgm;
	int bgmLength;
} GameModel;

typedef struct _Fragment
{
	RichTextChar ch;
	int64_t actionTimer;
	int64_t createTimer;
	int duration;
	int direction;
	int64_t speedTimer;
	int speed;
	int step;
	float x;
	float y;
	struct _Fragment* next;
	struct _Fragment* prev;
} Fragment;

typedef struct _Particle
{
	Rect rect;
	int direction;
	struct _Particle* next;
	struct _Particle* prev;
} Particle;

typedef struct _ParticleSystem
{
	int hurt;
	Position pos;
	GameModel* basic;
	GameModel* seed;
	int64_t gtimer;
	int interval;
	int64_t timer;
	int64_t ptimer; // power up timer
	int speed;
	int directionStart;
	int directionEnd;
	int missle;
	int burst;
	int cooldown;
	int index;
	int64_t actionTimer;
	Particle* particles;
	struct _ParticleSystem* next;
	struct _ParticleSystem* prev;
} ParticleSystem;

typedef enum
{
	typePlayer = 0,
	typeEnemy = 1,
	typeSpecial = 2,
	typeStatic = 3,
	typeBackground = 4
} SpiritType;

struct _Spirit;
typedef struct _Spirit
{
	SpiritType type;
	int life;
	int lifemax;
	GameModel* model;
	Rect rect;
	Rect bound;
	int z;
	int64_t timer;
	int speed;
	int boss;
	Position destpos;
	bool openfire;
	int gtimerbias;
	struct _Spirit* next;
	struct _Spirit* prev;
	ParticleSystem* pss;
} Spirit;

typedef enum
{
	ccText = 0,
	ccSelf,
	ccEnemy,
	ccFragment,
	ccCount
}CommonColorType;

void initGame(const void* buffer, RichTextColor** colorTablePtr, int* colorCount);
void deinitGame();
GameModel* getModel(const char* name);
int getIntAttr(GameModel* model, const char* key);
float getFloatAttr(GameModel* model, const char* key);
const char* getStringAttr(GameModel* model, const char* key);
void createFragment(RichTextChar c, float x, float y, int duration, int speed, int direction);
Fragment* destroyFragment(Fragment* f);
void drawFragments();
void breakSpiritToFragments(Spirit* spirit);
void generateParticle(ParticleSystem* ps, int basex, int basey);
Particle* destroyParticle(ParticleSystem* ps, Particle* p);
void attachWeapon(Spirit* spirit, const char* str, int x, int y);
ParticleSystem* detachWeapon(Spirit* spirit, ParticleSystem* ps);
void setWeapon(ParticleSystem* ps, GameModel* seed, int duration);
Spirit* createSpirit(SpiritType type, const char* str, int x, int y, int z);
Spirit* destroySpirit(Spirit* spirit);
void destroyAllSpirit();
int hasSpiritOfType(SpiritType type);
void setSpiritBound(Spirit* spirit, Rect bound);
void restrictSpiritDestPosBound(Spirit* spirit);
void setSpiritDestPos(Spirit* spirit, int x, int y);
void setSpiritSpeed(Spirit* spirit, int speed);
void modifySpiritText(Spirit* spirit, int index, int x, int y, const char* text);
Rect intersectRect(Rect a, Rect b);
bool isRectEmpty(Rect r);
bool hitTest(int x, int y, int y1, Rect r);
int getDirection(float x1, float y1, float x2, float y2);
bool intersectGraph(LevelImageHeader a, int ax, int ay, LevelImageHeader b, int bx, int by, int w, int h);
void drawGraph(LevelImageHeader* graph, int x, int y);
void drawText(const char* str, int x, int y, int colorIndex);
int getCommonColorIndexByName(GameModel* model, const char* name);
int getCommonColorIndex(CommonColorType type);

#endif // !_CORE_GAME_OBJECT_H_
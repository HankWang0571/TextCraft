#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <assert.h>
#include "Chiptune/sfxr_soundeffects.h"
#include "Scene.h"
#include "GameObject.h"
#include "Synth.h"

extern int64_t clock;
extern int sceneWidth;
extern int sceneHeight;
extern RichTextChar *scene;
extern Spirit *list;
extern Fragment* frags;

static LevelFileHeader* fileHeader;
static RichTextColor* colorTable;
static const char* stringTable;
static LevelModelAttribute* attributeTable;
static LevelModelHeader* modelTable;
static LevelImageHeader* imageTable;
static RichTextChar* imageData;
static GameModel* allModels;
static int commonColorIndices[ccCount] = { 0, };

void loadAllModels();
void unloadAllModels();
void initGame(const void* buffer, RichTextColor** colorTablePtr, int* colorCount)
{
	const char* sourceBuffer = (char *)buffer;
	fileHeader = (LevelFileHeader *)sourceBuffer;
	sourceBuffer += sizeof(LevelFileHeader);

	colorTable = (RichTextColor*)sourceBuffer;
	sourceBuffer += sizeof(RichTextColor) * fileHeader->colorCount;
	*colorTablePtr = colorTable;
	*colorCount = fileHeader->colorCount;

	stringTable = sourceBuffer;
	sourceBuffer += fileHeader->stringTableSize;

	attributeTable = (LevelModelAttribute*)sourceBuffer;
	sourceBuffer += sizeof(LevelModelAttribute) * fileHeader->attributeCount;

	modelTable = (LevelModelHeader*)sourceBuffer;
	sourceBuffer += sizeof(LevelModelHeader) * fileHeader->modelCount;

	// buffer是常量，而image table的参数会被修改，需要拷贝一次
	int imageTableSize = sizeof(LevelImageHeader) * fileHeader->imageCount;
	imageTable = (LevelImageHeader*)malloc(imageTableSize);
	memcpy(imageTable, sourceBuffer, imageTableSize);
	sourceBuffer += imageTableSize;

	imageData = (RichTextChar*)sourceBuffer;

	loadAllModels();

	GameModel* commonColorModel = getModel("CommonColor");
	commonColorIndices[ccText] = getCommonColorIndexByName(commonColorModel, "text");
	commonColorIndices[ccSelf] = getCommonColorIndexByName(commonColorModel, "self");
	commonColorIndices[ccEnemy] = getCommonColorIndexByName(commonColorModel, "enemy");
	commonColorIndices[ccFragment] = getCommonColorIndexByName(commonColorModel, "fragment");
}

void deinitGame()
{
	free(imageTable);
	unloadAllModels();
}

// 辅助函数：单个16进制字符转数字
static uint8_t hexCharToVal(char c) {
	c = tolower(c);
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
	return 0;
}

#define GET_SFXR_ATTR(name, member)\
{float x = getFloatAttr(model, name); if (x != 0) s->member = x; }

void loadAllModels()
{
	allModels = (GameModel*)malloc(sizeof(GameModel) * fileHeader->modelCount);

	memset(allModels, 0, sizeof(GameModel) * fileHeader->modelCount);

	for (int i = 0; i < fileHeader->modelCount; i++)
	{
		GameModel* model = allModels + i;

		model->name = stringTable + modelTable[i].nameEntry;
		model->attrs = attributeTable + modelTable[i].attriEntry;
		model->attrCount = modelTable[i].attriCount;
		model->images = imageTable + modelTable[i].imageEntry;
		model->imageCount = modelTable[i].imageCount;
		model->imageIndex = 0;
		for (int k = 0; k < model->imageCount; k++)
		{
			model->images[k].text = imageData + (int)model->images[k].start;
		}
		model->w = model->images[0].w;
		model->h = model->images[0].h;
		model->timer = clock;

		model->sfxrMode = getIntAttr(model, "sfxr");
		if (model->sfxrMode)
		{
			struct sfxr_Settings* s = (struct sfxr_Settings*)malloc(sizeof(struct sfxr_Settings));
			model->sfxrSettings = s;
			sfxr_Init(s);

			GET_SFXR_ATTR("wav", wave_type);
			GET_SFXR_ATTR("vol", volume);

			GET_SFXR_ATTR("env.atk", envelope.attackSec);
			GET_SFXR_ATTR("env.sst", envelope.sustainSec);
			GET_SFXR_ATTR("env.dcy", envelope.decaySec);
			GET_SFXR_ATTR("env.pch", envelope.punchPercent);

			GET_SFXR_ATTR("frq.bse", frequency.baseHz);
			GET_SFXR_ATTR("frq.sld", frequency.slideOctaves_s);
			GET_SFXR_ATTR("frq.sld2", frequency.slideOctaves_s2);

			GET_SFXR_ATTR("vbr.str", vibrato.strengthPercent);
			GET_SFXR_ATTR("vbr.spd", vibrato.speedHz);
			GET_SFXR_ATTR("vbr.dly", vibrato.delaySec);

			GET_SFXR_ATTR("arp.frq", arpeggiation.frequencySemitones);
			GET_SFXR_ATTR("arp.spd", arpeggiation.speedSec);

			GET_SFXR_ATTR("dty.cyc", duty.cyclePercent);
			GET_SFXR_ATTR("dty.swp", duty.sweepPercent_sec);

			GET_SFXR_ATTR("rtr.rte", retrigger.rateHz);

			GET_SFXR_ATTR("flg.ofs", flanger.offsetMs_sec);
			GET_SFXR_ATTR("flg.swp", flanger.sweepMs_sec2);

			GET_SFXR_ATTR("lpf.frq", lowPassFilter.cutoffFrequencyHz);
			GET_SFXR_ATTR("lpf.swp", lowPassFilter.cuttofSweep_sec);
			GET_SFXR_ATTR("lpf.rsn", lowPassFilter.resonancePercent);

			GET_SFXR_ATTR("hpf.frq", highPassFilter.cutoffFrequencyHz);
			GET_SFXR_ATTR("hpf.swp", highPassFilter.cuttofSweep_sec);
		}

		const char* bgm = getStringAttr(model, "bgm");
		if (bgm)
		{
			int bgmLength = (strlen(bgm) & 0xfffffffe) / 2;
			if (bgmLength > 1)
			{
				bgm += 2; // 去掉头部两个字节
				bgmLength -= 1;
				model->bgm = (uint8_t*)malloc(bgmLength);
				model->bgmLength = bgmLength;

				// 16进制字符串 → uint8_t 字节数组
				for (int i = 0; i < bgmLength; i++) {
					char high = bgm[i * 2];
					char low = bgm[i * 2 + 1];
					model->bgm[i] = (hexCharToVal(high) << 4) | hexCharToVal(low);
				}
			}
		}
	}
}

void unloadAllModels()
{
	for (int i = 0; i < fileHeader->modelCount; i++)
	{
		GameModel* model = allModels + i;
		if (model->sfxrSettings)
		{
			free(model->sfxrSettings);
		}
		if (model->bgm)
		{
			free(model->bgm);
		}
	}
	free(allModels);
}

GameModel* getModel(const char* name)
{
	for(int i = 0; i < fileHeader->modelCount; i++)
	{
		if(strcmp(allModels[i].name, name) == 0)
		{
			return &allModels[i];
		}
	}

	return NULL;
}

int getIntAttr(GameModel* model, const char* key)
{
	for (int i = 0; i < model->attrCount; i++)
	{
		if (strcmp(stringTable + model->attrs[i].keyEntry, key) == 0)
		{
			return model->attrs[i].value;
		}
	}

	return 0;
}

float getFloatAttr(GameModel* model, const char* key)
{
	for (int i = 0; i < model->attrCount; i++)
	{
		if (strcmp(stringTable + model->attrs[i].keyEntry, key) == 0)
		{
			return model->attrs[i].value / 1000000.f;
		}
	}

	return 0;
}

const char* getStringAttr(GameModel* model, const char* key)
{
	for (int i = 0; i < model->attrCount; i++)
	{
		if (strcmp(stringTable + model->attrs[i].keyEntry, key) == 0)
		{
			return stringTable + model->attrs[i].value;
		}
	}

	return 0;
}

int getCommonColorIndexByName(GameModel* model, const char* name)
{
	int index = getIntAttr(model, name);
	if (index >= 0 && index < model->images[0].w)
	{
		return model->images[0].text[index].i;
	}

	return 1;
}

int getCommonColorIndex(CommonColorType type)
{
	return commonColorIndices[type];
}

void createFragment(RichTextChar c, float x, float y, int duration, int speed, int direction)
{
	Fragment* f = (Fragment*)malloc(sizeof(Fragment));

	f->ch = c;
	f->x = x;
	f->y = y;
	f->duration = duration;
	f->speed = speed;
	f->speedTimer = clock;
	f->createTimer = clock;
	f->actionTimer = clock;
	f->direction = direction;
	f->step = rand();

	f->prev = 0;
	f->next = frags;
	if(frags)
	{
		frags->prev = f;
	}
	frags = f;
}

Fragment* destroyFragment(Fragment* f)
{
	if(f->prev)
	{
		f->prev->next = f->next;
	}
	else
	{
		frags = f->next;
	}
	
	if(f->next)
	{
		f->next->prev = f->prev;
	}

	Fragment *temp = f->next;
	free(f);
	return temp;
}

void drawFragments()
{
	Fragment* f = frags;

	while(f)
	{
		int x = (int) f->x;
		int y = (int) f->y;
		if(x >= 0 && x < sceneWidth && y >=0 && y < sceneHeight)
		{
			scene[y * sceneWidth + x] = f->ch;
		}
		f = f->next;
	}
}

void breakSpiritToFragments(Spirit* spirit)
{
	LevelImageHeader* graph = &spirit->model->images[spirit->model->imageIndex];
	RichTextChar ch;

	for(int i = 0; i < graph->h; i++)
	{
		for(int j = 0; j < graph->w; j++)
		{
			if(graph->text[i * graph->w + j].i)
			{
				int direction;
				if(i == graph->h / 2 && j == graph->w / 2) // 刚好处于中心
				{
					direction = rand() % 360;
				}
				else
				{
					direction = getDirection((float)j, (float)i, (float)graph->w / 2, (float)graph->h / 2);
					direction += rand() % 10 - 20;
				}
				createFragment(graph->text[i * graph->w + j],
					spirit->rect.x + j,
					spirit->rect.y + i,
					rand() % 200 + 500,
					rand() % 3 + 5,
					direction);

				ch = graph->text[i * graph->w + j];
			}
		}
	}


	// 附加效果
	if(graph->h * graph->w >= 100) // 大尺寸不增加附加效果
	{
		return;
	}
	for(int i = 0; i < graph->h * graph->w / 5; i++)
	{
		char plus[5] = "@*o+";
		ch.c = plus[rand() % 4];
		createFragment(ch,
			spirit->rect.x + (float)graph->w / 2,
			spirit->rect.y + (float)graph->h / 2,
			rand() % 200 + 1000,
			rand() % 5 + 10,
			rand() % 360);
	}
}

void generateParticle(ParticleSystem* ps, int basex, int basey)
{
	int direction = ps->directionStart + (ps->directionEnd - ps->directionStart) * ps->index / (ps->burst > 1 ? ps->burst - 1 : 1);
	Particle *p = (Particle *)malloc(sizeof(Particle));
	p->rect.x = (float)basex + ps->pos.x;
	p->rect.y = (float)basey + ps->pos.y;
	p->rect.w = ps->seed->w;
	p->rect.h = ps->seed->h;
	p->direction = direction;
	ps->index++;
	if(ps->index >= ps->burst) // 进入冷却状态
	{
		ps->index = 0;
		if(ps->cooldown)
		{
			ps->gtimer = ROUNDBEAT2(clock + ps->cooldown);
		}
	}

	p->prev = 0;
	p->next = ps->particles;
	if(ps->particles)
	{
		ps->particles->prev = p;
	}
	ps->particles = p;
}

Particle* destroyParticle(ParticleSystem* ps, Particle* p)
{
	if(p->prev)
	{
		p->prev->next = p->next;
	}
	else
	{
		ps->particles = p->next;
	}
	
	if(p->next)
	{
		p->next->prev = p->prev;
	}

	Particle *temp = p->next;
	free(p);
	return temp;
}

void setWeapon(ParticleSystem* ps, GameModel* seed, int duration)
{
	if (!ps || !seed)
	{
		return;
	}

	ps->seed = seed;
	ps->hurt = getIntAttr(ps->seed, "hurt");
	ps->interval = getIntAttr(ps->seed, "interval");
	ps->speed = getIntAttr(ps->seed, "speed");
	ps->directionStart = getIntAttr(ps->seed, "dstart");
	ps->directionEnd = getIntAttr(ps->seed, "dend");
	ps->burst = getIntAttr(ps->seed, "burst");
	ps->cooldown = getIntAttr(ps->seed, "cd");
	ps->missle = getIntAttr(ps->seed, "missle");
	ps->gtimer = clock;
	ps->timer = clock;
	ps->ptimer = duration ? duration + clock : 0;
	ps->index = 0;
	ps->particles = 0;
	if (ps->burst && ps->cooldown) // 长周期向BEAT4对齐
	{
		ps->cooldown = ROUNDBEAT4((ps->burst - 1) * ps->interval + ps->cooldown) -
			(ps->burst - 1) * ps->interval;
		if (ps->cooldown < 0)
		{
			ps->cooldown = 0;
		}
	}
}

void attachWeapon(Spirit * spirit, const char* str, int x, int y)
{
	ParticleSystem * ps = (ParticleSystem *)malloc(sizeof(ParticleSystem));
	ps->basic = getModel(str);

	setWeapon(ps, ps->basic, 0);

	ps->pos.x = x;
	ps->pos.y = y;

	ps->prev = 0;
	ps->next = spirit->pss;
	if(spirit->pss)
	{
		spirit->pss->prev = ps;
	}
	spirit->pss = ps;
}

ParticleSystem* detachWeapon(Spirit* spirit, ParticleSystem* ps)
{
	Particle *p = ps->particles;
	while(p)
	{
		p = destroyParticle(ps, p);
	}

	if(ps->prev)
	{
		ps->prev->next = ps->next;
	}
	else
	{
		spirit->pss = ps->next;
	}
	
	if(ps->next)
	{
		ps->next->prev = ps->prev;
	}

	ParticleSystem *temp = ps->next;
	free(ps);
	return temp;
}

Spirit* createSpirit(SpiritType type, const char* str, int x, int y, int z)
{
	Spirit* spirit = (Spirit *)malloc(sizeof(Spirit));
	spirit->type = type;
	spirit->model = getModel(str);
	spirit->rect.x = (float)x;
	spirit->rect.y = (float)y;
	spirit->rect.w = spirit->model->w;
	spirit->rect.h = spirit->model->h;
	spirit->z = z;
	spirit->life = getIntAttr(spirit->model, "life");
	spirit->speed = getIntAttr(spirit->model, "speed");
	spirit->boss = getIntAttr(spirit->model, "boss");
	spirit->lifemax = spirit->life;
	spirit->destpos.x = x;
	spirit->destpos.y = y;
	spirit->openfire = true;
	spirit->timer = clock;
	spirit->gtimerbias = 0;
	spirit->pss = 0;

	// 创建武器
	for(int i = 0; i < 10; i++)
	{
		char wn[16];

		sprintf(wn, "weapon%dname", i + 1);

		const char* weaponName = getStringAttr(spirit->model, wn);
		if(weaponName)
		{
			char wx[16], wy[16];
			sprintf(wx, "weapon%dx", i + 1);
			sprintf(wy, "weapon%dy", i + 1);
			attachWeapon(spirit,
				weaponName,
				getIntAttr(spirit->model, wx),
				getIntAttr(spirit->model, wy));
		}
		else
		{
			break;
		}
	}

	Spirit* s = list;
	Spirit* tail = 0;
	while(s)
	{
		if(spirit->z >= s->z)
		{
			break;
		}
		if(!s->next)
		{
			tail = s;
		}
		s = s->next;
	}

	if(s) // 链表头或链表中
	{
		if(s->prev)
		{
			s->prev->next = spirit;
		}
		else
		{
			list = spirit;
		}
		
		spirit->prev = s->prev;
		spirit->next = s;
		s->prev = spirit;
	}
	else if(tail) // 链表尾
	{
		spirit->next = 0;
		spirit->prev = tail;
		tail->next = spirit;
	}
	else // 空链表
	{
		spirit->next = 0;
		spirit->prev = 0;
		list = spirit;
	}

	return spirit;
}

Spirit * destroySpirit(Spirit * spirit)
{
	ParticleSystem *ps = spirit->pss;
	while(ps)
	{
		ps = detachWeapon(spirit, ps);
	}

	if(spirit->prev)
	{
		spirit->prev->next = spirit->next;
	}
	else
	{
		list = spirit->next;
	}
	
	if(spirit->next)
	{
		spirit->next->prev = spirit->prev;
	}

	Spirit *temp = spirit->next;
	free(spirit);
	return temp;
}

void destroyAllSpirit()
{
	Spirit *s = list;
	while(s)
	{
		s = destroySpirit(s);
	}
	list = 0;
}

int hasSpiritOfType(SpiritType type)
{
	Spirit *s = list;
	int number = 0;

	while(s)
	{
		if(s->type == type)
		{
			number++;
		}
		s = s->next;
	}

	return number;
}

void setSpiritBound(Spirit* spirit, Rect bound)
{
	spirit->bound = bound;
}

void restrictSpiritDestPosBound(Spirit* spirit)
{
	if(spirit->destpos.x + spirit->rect.w > spirit->bound.x + spirit->bound.w)
	{
		spirit->destpos.x = (int)(spirit->bound.x + spirit->bound.w - spirit->rect.w);
	}
	else if(spirit->destpos.x < spirit->bound.x)
	{
		spirit->destpos.x = (int)spirit->bound.x;
	}

	if(spirit->destpos.y < spirit->bound.y)
	{
		spirit->destpos.y = (int)spirit->bound.y;
	}
	else if(spirit->destpos.y + spirit->rect.h >= spirit->bound.y + spirit->bound.h)
	{
		spirit->destpos.y = (int)(spirit->bound.y + spirit->bound.h - spirit->rect.h);
	}
}

void setSpiritDestPos(Spirit *spirit, int x, int y)
{
	spirit->destpos.x = x;
	spirit->destpos.y = y;
}

void setSpiritSpeed(Spirit *spirit, int speed)
{
	spirit->speed = speed;
}

void modifySpiritText(Spirit *spirit, int index, int x, int y, const char* text)
{
	RichTextChar* offset = spirit->model->images[index].text + spirit->model->images[index].w * y + x;
	while(*text)
	{
		// 如果为空格，颜色可能不对，使用前一个字符的颜色
		if(offset->c == ' ' && offset > spirit->model->images[index].text)
		{
			*offset = *(offset - 1);
		}
		(offset++)->c = *text++;
	}
}

Rect intersectRect(Rect a, Rect b)
{
  // check for total exclusion
    if (((int)a.x + a.w > (int)b.x) &&
        ((int)a.x < (int)b.x + b.w) &&
        ((int)a.y + a.h > (int)b.y) &&
        ((int)a.y < (int)b.y + b.h))
    {
        Rect temp;

        // fill in temp with the intersection
        temp.x = (float)(int)((a.x > b.x) ? a.x : b.x);
        temp.y = (float)(int)((a.y > b.y) ? a.y : b.y);
        temp.w = (int)(((a.x + a.w < b.x + b.w) ? a.x + a.w : b.x + b.w) - temp.x);
        temp.h = (int)(((a.y + a.h < b.y + b.h) ? a.y + a.h : b.y + b.h) - temp.y);

        return temp;
    }
    else
    {
		Rect temp = {0, 0, 0, 0};
        return temp;
    }
}

bool isRectEmpty(Rect r)
{
	return (!r.w || !r.h);
}

bool hitTest(int x, int y, int y1, Rect r)
{
	return (x >= (int)(r.x)
		&& x < (int)(r.x) + r.w
		&& 2 * y + y1 >= (int)(r.y) * 2 - 1
		&& 2 * y + y1 < (int)(r.y) * 2 + r.h * 2 + 1);
}

int getDirection(float x1, float y1, float x2, float y2)
{
	int direction = (int)(atanf((y2 - y1) * 2 / (x1 - x2)) * 180 / PI);
	if(x1 < x2) direction += 180;
	if(direction < 0)
	{
		direction += 360;
	}

	return direction;
}

bool intersectGraph(LevelImageHeader a, int ax, int ay, LevelImageHeader b, int bx ,int by, int w, int h)
{
	int i; int j;
	for(i = 0; i < w; i++)
	{
		for(j = 0; j < h; j++)
		{
			if(a.text[(j + ay) * a.w + i + ax].i
				&& b.text[(j + by) * b.w + i + bx].i)
				return true;
		}
	}

	return false;
}

void drawGraph(LevelImageHeader* image, int x, int y)
{
	int i, j;
	int left, right, up, down;
	left = (x > 0) ? 0 : -x;
	right = (x + image->w <= sceneWidth) ?  image->w : sceneWidth - x;
	up = (y > 0) ? 0 : -y;
	down = (y + image->h <= sceneHeight) ?  image->h : sceneHeight - y;

	for(i = up; i < down; i++)
	{
		for(j = left; j < right; j++)
		{
			if(image->text[i * image->w + j].i)
			{
				scene[(y + i) * sceneWidth + (x + j)] = image->text[i * image->w + j];
				//assert((y + i) * sceneWidth + (x + j) < sceneWidth * sceneHeight);
			}
		}
	}
}

void drawText(const char* str, int x, int y, int colorIndex)
{
	int len = (int)strlen(str);
	int i, j;
	int left, right, up, down;
	left = (x > 0) ? 0 : -x;
	right = (x + len <= sceneWidth) ?  len : sceneWidth - x;
	up = (y > 0) ? 0 : -y;
	down = (y + 1 <= sceneHeight) ?  1 : sceneHeight - y;

	for(i = up; i < down; i++)
	{
		for(j = left; j < right; j++)
		{
			scene[(y + i) * sceneWidth + (x + j)].c = str[j];
			scene[(y + i) * sceneWidth + (x + j)].i = colorIndex;
		}
	}
}

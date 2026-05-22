

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <assert.h>
#include "Scene.h"
#include "GameObject.h"
#include "Synth.h"

int inited = 0;
int sceneWidth = 0;
int sceneHeight = 0;
int sceneDepth = 0;
float cameraMove = 0;
float sceneSpeed = 3.0f;
int64_t sceneSpeedTimer = 0;
int64_t sceneAccelerationTimer = 0;
int64_t clock;
RichTextChar *scene = 0;
int lastNote = 0;

Spirit *list = 0,  *player = 0, *enemy = 0, *boss = 0, *playOver = 0, *playAgain = 0, *levelUp = 0, *menu = 0;
int bgmEnable = 1;
int instBloomOfMine = 26;
Fragment* frags = 0;
int level = 0;
int maxLevels = 0;
int maxStars = 0;
int maxPictures = 0;
int maxLostWords = 0;
int maxWinWords = 0;
int64_t startTimer = 0;
int64_t endTimer = 0;
int64_t clashTimer = 0;
int blooming = 0;

void createStartSpirit()
{
	// 创建玩家
	player = createSpirit(typePlayer, "Player", 5, sceneHeight / 2, 0);
	
#if 0//invincible test
	player->pss->hurt = 5;
	player->lifemax = 2000;
	player->life = 2000;
#endif

	// 创建分享按钮
	menu = createSpirit(typeStatic, "Menu", sceneWidth - 26, -7, -1);

	// 创建星幕背景
	cameraMove = (float)sceneWidth;
	for(int i = 0; i < sceneHeight * sceneWidth / 100; i++)
	{
		char name[10];
		int temp1 = maxStars + 1;
		int temp2 = temp1 * temp1 * temp1 * temp1 - 1;
		int index = temp1 - (int)(sqrt(sqrt((float)(rand() % temp2 + 1)))); // 根据不同概率产生大小星星
		sprintf(name, "Star%d", index);
		createSpirit(typeBackground, name,
			rand() % sceneWidth,
			rand() % sceneHeight,
			sceneDepth - index * sceneDepth / maxStars + 1);
	}
}

void initScene(const void *buffer, int64_t c, int width, int height, int depth, RichTextColor** colorTablePtr, int* colorCount)
{
	if(inited)return; // Android下可能会被init多次
	inited = 1;

	initGame(buffer, colorTablePtr, colorCount);
	clock = c;
	srand((unsigned int)c); // 产生随机种子
	sceneSpeedTimer = clock;
	sceneAccelerationTimer = clock;
	startTimer = clock;
	sceneWidth = width;
	sceneHeight = height;
	sceneDepth = depth;

	scene = (RichTextChar *)malloc(sceneWidth * sceneHeight * sizeof(RichTextChar));

	// 获取全局属性
	GameModel* global = getModel("Global");
	maxLevels = getIntAttr(global, "levels");
	level = getIntAttr(global, "startlevel");
	maxStars = getIntAttr(global, "stars");
	maxPictures = getIntAttr(global, "pictures");
	maxLostWords = getIntAttr(global, "lostwords");
	maxWinWords = getIntAttr(global, "winwords");

	// 音效初始化
	sfxrInit();
	sfxrPlayBgm(global->bgm, global->bgmLength, 0);

	// 创建LOGO
	createSpirit(typeBackground, "Global", (sceneWidth - global->images[0].w) / 2, (sceneHeight - global->images[0].h) / 2, 1);
	createStartSpirit();
}

void restartScene(int64_t c)
{
	if(!playOver || !playAgain)
	{
		return;
	}

	clock = c;
	breakSpiritToFragments(playOver);

	level = 0;
	player = 0;
	enemy = 0;
	boss = 0;
	levelUp = 0;
	playOver = 0;
	playAgain = 0;
	startTimer = clock;

	destroyAllSpirit();
	createStartSpirit();
}

void clearScene()
{
	int i, j;
	for(i = 0; i < sceneHeight; i++)
	{
		for(j = 0; j < sceneWidth; j++)
		{
			scene[i * sceneWidth + j].c = ' ';
			scene[i * sceneWidth + j].i = 0;
		}
	}
}

void march()
{
	if(!player || level >= maxLevels)
	{
		return;
	}

	if(hasSpiritOfType(typeEnemy) == 1 && boss && boss->openfire)
	{
		int number = 8;
		for(int i = 0; i < number; i++)
		{
			Spirit* s = createSpirit(typeEnemy, "EnemyTiny",
				(int)(boss->rect.x) + 4 + (i % 4) * 5,
				(int)(boss->rect.y) + 7 + (i / 4) * 6,
				-1);
			int x = sceneWidth * 2 / 3;
			int y = sceneHeight * (i + 1) / (number + 1);
			setSpiritDestPos(s, x, y - s->rect.h / 2);
			Rect bound = {0, 0, sceneWidth * 2 / 3, sceneHeight};
			setSpiritBound(s, bound);		
		}
	}

	if(hasSpiritOfType(typeEnemy) || (levelUp && levelUp->rect.y > 0))
	{
		return;
	}

	char name[32];
	sprintf(name, "Enemy%d", level + 1);

	int number = 6 - level;
	if(number <= 0)
	{
		number = 1;
	}

	int gtimerbias = 0;
	for(int i = 0; i < number; i++)
	{
		int x = sceneWidth * 2 / 3 + sceneWidth / 3 * abs(number + 1 - (i + 1) * 2) / (number + 1);
		int y = sceneHeight * (number - i) / (number + 1);
		Spirit* s = createSpirit(typeEnemy, name, 0, 0, 0);
		if(s->boss) boss = s;
		s->rect.x = (float)x + sceneWidth * 2 / 3;
		s->rect.y = (float)y - s->rect.h / 2;
		setSpiritDestPos(s, x, y - s->rect.h / 2);
		s->openfire = false;
		int heightBound = sceneHeight / (number + 1);
		if(heightBound < s->rect.h * 3 / 2)
		{
			heightBound = s->rect.h * 3 / 2;
		}
		Rect bound = {(float)x, (float)y - heightBound / 2, sceneWidth / 3 / (number / 2 + 1), heightBound};
		if (bound.h > sceneHeight)
		{
			bound.h = sceneHeight;
		}
		if (bound.w > sceneWidth / 3)
		{
			bound.w = sceneWidth / 3;
		}
		if (bound.y < 0)
		{
			bound.y = 0;
		}
		if (bound.y + bound.h > sceneHeight)
		{
			bound.y = (float)sceneHeight - bound.h;
		}
		setSpiritBound(s, bound);
		s->gtimerbias = gtimerbias;
		gtimerbias += BEAT2 + (rand() % 2) * BEAT;
	}

	// 背景画
	if(level % 2 == 0)
	{
		char name[32];
		sprintf(name, "Picture%d", level / 2 % maxPictures + 1);

		Spirit * s = createSpirit(typeBackground, name, sceneWidth + sceneWidth / 3, 1, 1);
		s->rect.y = (float)(sceneHeight - s->rect.h) / 2;
	}
}

void onTouch(int x, int y, int flags, int *button)
{
	*button = 0;
	int y1 = 0;

	if(flags & touchUp) // 点击按钮
	{
		if(playAgain && hitTest(x, y, y1, playAgain->rect))
		{
			*button = 1;
		}
		else if(menu && hitTest(x, y, y1, menu->rect))
		{
			Rect shareRect = {menu->rect.x, menu->rect.y, menu->rect.w, 1};
			Rect musicRect = {menu->rect.x, menu->rect.y + 2, menu->rect.w, 1};
			Rect instRect = {menu->rect.x, menu->rect.y + 4, menu->rect.w, 1};

			if(hitTest(x, y, y1, shareRect)) // share
			{
				*button = 2;
				menu->rect.y = 1.f - menu->rect.h;
				setSpiritDestPos(menu, (int)menu->rect.x, - menu->rect.h);
			}
			else if(hitTest(x, y, y1, musicRect)) // music
			{
				bgmEnable = 1 - bgmEnable;
				if(!bgmEnable)
				{
					//playMidi(channelBack, midiStop, 40, 0);
				}
				else
				{
					if(!playAgain)
					{
						//playMidi(channelBack, midiStart, 40, volumeBack);
					}
				}
				sfxrEnableBgm(bgmEnable);
				setSpiritDestPos(menu, (int)menu->rect.x, - menu->rect.h);

				char state[16];
				sprintf(state, "Music:%s", bgmEnable ? "On " : "Off");
				modifySpiritText(menu, 0, 1, (int)musicRect.y, state);
			}
			else if(hitTest(x, y, y1, instRect)) // instruments
			{
				/**/if (x < instRect.x + instRect.w / 2)
				{
					instBloomOfMine--;
					if(instBloomOfMine < 0)
					{
						instBloomOfMine = 111;
					}
				}
				else
				{
					instBloomOfMine++;
					if(instBloomOfMine > 111)
					{
						instBloomOfMine = 0;
					}
				}
				char inst[16];
				sprintf(inst, "I.%03d", instBloomOfMine);
				modifySpiritText(menu, 0, 3, (int)instRect.y, inst);
			}
			else
			{
				if(menu->rect.y + menu->rect.h / 2 < 0)
				{
					setSpiritDestPos(menu, (int)(menu->rect.x), 0);
				}
				else
				{
					setSpiritDestPos(menu, (int)(menu->rect.x), -menu->rect.h);
				}
			}
		}
		else // 点击其他地方，也缩回菜单
		{
			setSpiritDestPos(menu, (int)(menu->rect.x), - menu->rect.h);
		}
		return;
	}
	else if((flags & touchMove) && player/* && !playAgain*/) // 控制玩家飞机
	{
		if(menu && hitTest(x, y, 0, menu->rect)) // menu 不影响飞机
		{
			return;
		}

		if(flags & touchScreen)
		{
			x = x + 7; // 避免飞机被手指压住
		}
		player->destpos.x = x - player->rect.w / 2;
		player->destpos.y = y - player->rect.h / 2;

		if(player->destpos.x < 0)
		{
			player->destpos.x = 0;
		}
		else if(player->destpos.x + player->rect.w > sceneWidth)
		{
			player->destpos.x = sceneWidth - player->rect.w;
		}

		if(player->destpos.y < 0)
		{
			player->destpos.y = 0;
		}
		else if(player->destpos.y + player->rect.h >= sceneHeight)
		{
			player->destpos.y = sceneHeight - player->rect.h;
		}
	}
}

void stepScene()
{
	Spirit *s = list;

	while(s)
	{
		if(s->type == typeEnemy && s->openfire && !player)// 移动到场外
		{
			s->openfire = false;
			setSpiritDestPos(s, (int)s->rect.x - sceneWidth, (int)s->rect.y);
		}

		// 移动到指定地点
		if(s->speed)
		{
			int64_t elapse = clock - s->timer;
			if(elapse < 0) // 时间溢出
			{
				elapse = 0;
			}
			s->timer = clock;
			float dm = (float)(s->speed * elapse) / 1000;
			float dx = s->destpos.x - s->rect.x, dy = (s->destpos.y - s->rect.y) * 2, dv = sqrtf(dx * dx + dy * dy);
			if(s->type == typeEnemy || s->type == typeStatic)
			{
				if(dm > dv / 2 && dm > 1.0f) // 快到达时减速效果
				{
					dm /= 2;
				}
				if(s->type == typeEnemy && s->openfire) // 敌机开火时减速
				{
					dm *= 0.2f;
				}
			}

			if(fabs(dv) < 0.01f || dm > dv)
			{
				s->rect.x = (float)(s->destpos.x);
				s->rect.y = (float)(s->destpos.y);

				if(s->type == typeEnemy)
				{
					if(s->rect.x < 0) // 场外销毁
					{
						s = destroySpirit(s);
						enemy = 0;
						continue;
					}
					else if(player) // 确定下一个目标点
					{
						if(!s->openfire)
						{
							blooming = 1;
							sfxrPlayBgm(s->model->bgm, s->model->bgmLength, 1);
							s->openfire = true; // 第一次到达目标地点后才开火
							ParticleSystem * ps = s->pss;
							while(ps)
							{
								ps->gtimer = ROUNDBEAT2(clock + s->gtimerbias); // 音视同步
								ps = ps->next;
							}
						}
						s->destpos.x += (rand() % 11) - 5;
						s->destpos.y += (rand() % 11) - 5;
						restrictSpiritDestPosBound(s);
					}
				}
				else if(strcmp(s->model->name, "YouWin") == 0 && !playAgain)
				{
					playAgain = createSpirit(typeStatic, "PlayAgain", sceneWidth / 2 - 5, sceneHeight - 2, 0);
					playAgain->rect.x = (float)(sceneWidth - playAgain->rect.w) / 2;
				}
				else if(strcmp(s->model->name, "GameOver") == 0 && !playAgain)
				{
					playAgain = createSpirit(typeStatic, "PlayAgain", sceneWidth / 2 - 5, sceneHeight - 2, 0);
					playAgain->rect.x = (float)(sceneWidth - playAgain->rect.w) / 2;
				}
			}
			else
			{
				s->rect.x += dx * dm / dv;
				s->rect.y += dy * dm / dv / 2;

				// 掉落物品改变方向
				if(s->type == typeSpecial)
				{
					if(s->rect.x < 2)
					{
						s->rect.x = 2;
						s->destpos.x = -s->destpos.x;
						s->life--;
					}
					else if(s->rect.x + s->rect.w > sceneWidth - 2)
					{
						s->rect.x = (float)sceneWidth - 2 - s->rect.w;
						s->destpos.x = -s->destpos.x;
						s->life--;
					}
					if(s->rect.y < 1)
					{
						s->rect.y = 1;
						s->destpos.y = -s->destpos.y;
						s->life--;
					}
					else if(s->rect.y + s->rect.h > sceneHeight - 1)
					{
						s->rect.y = (float)sceneHeight - 1 - s->rect.h;
						s->destpos.y = -s->destpos.y;
						s->life--;
					}
					if(s->life <= 0)
					{
						s = destroySpirit(s);
						continue;
					}

					if(player)
					{
						Rect temp = intersectRect(player->rect, s->rect);
						if(!isRectEmpty(temp)
							&& intersectGraph(player->model->images[player->model->imageIndex], (int)(temp.x - player->rect.x), (int)(temp.y - player->rect.y),
							s->model->images[s->model->imageIndex], (int)(temp.x - s->rect.x), (int)(temp.y - s->rect.y),
							temp.w, temp.h))
						{
							// powerup
							const char* weaponName = getStringAttr(s->model, "powerup");
							setWeapon(player->pss, getModel(weaponName), 7000);

							sfxrKick(s->model->sfxrSettings);

							s = destroySpirit(s);

							continue;
						}
					}
				}
			}
		}

		// 执行Spirit动画
		if(s->model->imageCount > 1 && s->model->timer <= clock)
		{
			s->model->timer = ROUNDBEAT2(clock + BEAT4);
			s->model->imageIndex++;
			if(s->model->imageIndex >= s->model->imageCount)
			{
				s->model->imageIndex = 0;
			}
		}

		ParticleSystem * ps = s->pss;
		while(ps)
		{
			// 执行Particle动画
			if(ps->seed->imageCount > 1 && ps->seed->timer <= clock)
			{
				ps->seed->timer = ROUNDBEAT2(clock + BEAT4);
				ps->seed->imageIndex++;
				if(ps->seed->imageIndex >= ps->seed->imageCount)
				{
					ps->seed->imageIndex = 0;
				}
			}

			// 产生新的粒子
			if(s->openfire && ps->gtimer <= clock && blooming)
			{
				ps->gtimer = clock + ps->interval;

				if(s->type == typeEnemy && player)
				{
					if(ps->index == 0 && !ps->missle) // 重新设定方向
					{
						int bias = (ps->directionEnd - ps->directionStart) / 2;
						int direction = getDirection(player->rect.x + player->rect.w / 2 ,
							player->rect.y + player->rect.h / 2,
							s->rect.x + ps->pos.x,
							s->rect.y + ps->pos.y);
						direction += rand() % 21 - 10;
						if(direction <= 120)
						{
							direction = 120;
						}
						else if(direction >= 240)
						{
							direction = 240;
						}
						ps->directionStart = direction - bias;
						ps->directionEnd = direction + bias;
					}
				}

				if (ps->seed->sfxrMode == 1 || (ps->seed->sfxrMode == 2 && ps->index == 0))
				{
					float mutate = s->lifemax > 0 ? (1 - (float)s->life / s->lifemax) / 50 : 0;
					sfxrKickMutate(ps->seed->sfxrSettings, mutate);
				}

				generateParticle(ps, (int)(s->rect.x), (int)(s->rect.y));
			}

			// 移动和销毁粒子
			Particle * p = ps->particles;
			int64_t elapse = (int)(clock - ps->timer);
			if(elapse < 0) // 时间溢出
			{
				elapse = 0;
			}
			ps->timer = clock;

			while(p)
			{
				p->rect.x += cosf(PI * p->direction / 180) * elapse * ps->speed / 1000;
				p->rect.y -= sinf(PI * p->direction / 180) * elapse * ps->speed / 1000 / 2; //垂直速度应只有水平的一半

				// 玩家子弹速度要比飞机快
				if(s == player && p->rect.x < s->rect.x + s->rect.w)
				{
					p->rect.x = s->rect.x + s->rect.w;
				}

				if(p->rect.x + p->rect.w < 0 || p->rect.x > sceneWidth || p->rect.y + p->rect.h < 0 || p->rect.y > sceneHeight)
				{
					p = destroyParticle(ps, p);
				}
				else
				{
					p = p->next;
				}
			}
			ps = ps->next;
		}
		s = s->next;
	}
}

void checkFragments()
{
	Fragment* f = frags;

	while(f)
	{
		// 计算位置
		int64_t elapse = clock - f->speedTimer;
		if(elapse < 0) // 时间溢出
		{
			elapse = 0;
		}
		f->speedTimer = clock;

		f->x += cosf(PI * f->direction / 180) * elapse * f->speed / 1000;
		f->y -= sinf(PI * f->direction / 180) * elapse * f->speed / 1000 / 2; //垂直速度应只有水平的一半

		// 字符动画
		if(f->actionTimer <= clock)
		{
			f->actionTimer = ROUNDBEAT2(clock + BEAT2);
			char action1[5] = "|-/\\";
			char action2[9] = "L<FA7>JV";
			char* pos = strchr(action1, f->ch.c);
			if(pos)
			{
				f->ch.c = action1[(pos - action1 + f->step) % 4];
			}
			pos = strchr(action2, f->ch.c);
			if(pos)
			{
				f->ch.c = action2[(pos - action2 + f->step) % 8];
			}
		}

		// 计算生存时间
		elapse = clock - f->createTimer;
		if(elapse < 0 || elapse > f->duration)
		{
			f = destroyFragment(f);
		}
		else
		{
			// fade out
			f = f->next;
		}
	}
}

void moveCamera()
{
	Spirit *s = list;
	int hasEnemy = hasSpiritOfType(typeEnemy);

	// 计算速度
	int64_t elapse = clock - sceneAccelerationTimer;
	if(elapse < 0) // 时间溢出
	{
		elapse = 0;
	}
	sceneSpeed += (hasEnemy ? -1.f : 1.f) * elapse / 1000;
	if(sceneSpeed < 3.0f)sceneSpeed = 3.0f;
	else if(sceneSpeed > 3.0f)sceneSpeed = 3.0f;
	sceneAccelerationTimer = clock;

	// 计算坐标
	elapse = clock - sceneSpeedTimer;
	if(elapse < 0) // 时间溢出
	{
		elapse = 0;
	}
	cameraMove += sceneSpeed * elapse / 1000;

	s = list;
	while(s)
	{
		if(s->type == typeBackground)
		{
			// 移动Spirit
			s->rect.x -= (float)(sceneDepth - s->z) / sceneDepth * sceneSpeed * elapse / 1000;

			// 移动粒子
			ParticleSystem * ps = s->pss;
			while(ps)
			{
				Particle * p = ps->particles;
				while(p)
				{
					p->rect.x -= (float)(sceneDepth - s->z) / sceneDepth * sceneSpeed * elapse / 1000;
					p = p->next;
				}
				ps = ps->next;
			}
		}

		s = s->next;
	}
	sceneSpeedTimer = clock;

	// 出现再玩一次时开始弹幕。
	#define MAX_WORD_LINES 2 // 弹幕行数
	static Spirit * word[MAX_WORD_LINES] = {0};
	static int wordIndex = -1;

	if (wordIndex < 0)
	{
		wordIndex = rand();
	}
	if(playAgain)
	{
		char name[32];
		for(int i = 1; i < MAX_WORD_LINES; i++)
		{
			// 上一条弹幕已经过了屏幕3/4处，生成新弹幕
			if (!word[i] || word[i]->rect.x + word[i]->rect.w < sceneWidth * 3 / 4)
			{
				wordIndex += rand() % 3 + 1;
				if(player)
				{
					sprintf(name, "WinWord%d", wordIndex % maxWinWords + 1);
				}
				else
				{
					sprintf(name, "LostWord%d", wordIndex % maxLostWords + 1);
				}
				word[i] = createSpirit(typeBackground, name, sceneWidth + rand() % 4, i, -10);
			}
		}
	}
	else
	{
		for(int i = 1; i < MAX_WORD_LINES; i++)word[i] = 0;
	}

	// 生成新背景
	if(cameraMove >= sceneWidth)
	{
		// 删除所有场外背景物体
		s = list;
		while(s)
		{
			if((s->type == typeBackground
				&& s->rect.x + s->rect.w < 0)
				|| (strncmp(s->model->name, "Star", 4) == 0
				&& s->rect.x > sceneWidth))
			{
				s = destroySpirit(s);
			}
			else
			{
				s = s->next;
			}
		}

		// 创建后续背景星幕
		for(int i = 0; i < sceneHeight * sceneWidth / 100; i++)
		{
			int temp1 = maxStars + 1;
			int temp2 = temp1 * temp1 * temp1 * temp1 - 1;
			char name[10];
			int index = temp1 - (int)(sqrt(sqrt((float)(rand() % temp2 + 1)))); // 根据不同概率产生大小星星
			sprintf(name, "Star%d", index);
			createSpirit(typeBackground, name,
				rand() % sceneWidth + sceneWidth,
				rand() % sceneHeight,
				sceneDepth - index * sceneDepth / maxStars + 1);
		}

		cameraMove = 0;
	}
}

void fight()
{
	if(!player)
	{
		return;
	}

	ParticleSystem * ps = player->pss;
	while(ps)
	{
		if(!ps->hurt)
		{
			ps = ps->next;
			continue;
		}

		// 判断是否命中
		Particle * p = ps->particles;

		while(p)
		{
			bool hit = false;
			Spirit *s = list;
			while(s)
			{
				if(s->type != typeEnemy)
				{
					s = s->next;
					continue;
				}

				Rect temp = intersectRect(p->rect, s->rect);
				if(!isRectEmpty(temp) && intersectGraph(ps->seed->images[ps->seed->imageIndex], (int)(temp.x - p->rect.x), (int)(temp.y - p->rect.y),
					s->model->images[s->model->imageIndex], (int)(temp.x - s->rect.x), (int)(temp.y - s->rect.y),
					temp.w, temp.h))
				{
					enemy = s;
					hit = true;
					sfxrHit(1);
					s->life -= ps->hurt;
					if(s->life <= 0 && (BEAT2 - clock % BEAT2) > 100)
					{
						s->life = 1; // die another day;
					}
					if(s->life <= 0)
					{
						// 掉落物品
						static int64_t lastSpecialTime = 0;
						if(clock - lastSpecialTime > 5000 && rand() % 8 == 7)
						{
							lastSpecialTime = clock;
							const char* specialname[2] = {"Laser", "Cannon"};
							Spirit * special = createSpirit(typeSpecial, specialname[rand() % 2],
								(int)s->rect.x + s->rect.w / 2,
								(int)s->rect.y + s->rect.h / 2,
								0);
							setSpiritDestPos(special, -10000, -5000);
						}

						int times = s->lifemax / 12 * 4;
						if(times > 32) times = 32;
						sfxrExplosion(sqrtf(s->lifemax / 100.f));

						breakSpiritToFragments(s);
						destroySpirit(s);
						enemy = 0;
						if(s == boss)
						{
							boss = 0;
							Spirit* ss = list;
							while(ss) // 删除其余所有敌人
							{
								ss = (ss->type == typeEnemy) ? destroySpirit(ss) : ss->next;
							}
						}

						if(!hasSpiritOfType(typeEnemy)) // 敌人已经消灭完
						{
							if(level < maxLevels - 1) // 升级
							{
								blooming = 0;
								if(!levelUp) levelUp = createSpirit(typeStatic, "LevelUp", sceneWidth / 2, sceneHeight / 2, 0);
								sfxrPlayBgm(levelUp->model->bgm, levelUp->model->bgmLength, 0);
								levelUp->rect.x = (float)(sceneWidth - levelUp->rect.w) / 2;
								levelUp->rect.y = (float)sceneHeight / 2;
								setSpiritDestPos(levelUp, (sceneWidth - levelUp->rect.w) / 2, -10);

								// 增加33%玩家生命
								player->life += player->lifemax / 3;
								if (player->life > player->lifemax)
								{
									player->life = player->lifemax;
								}
							}
							else // 胜利
							{
								player->openfire = false;
								endTimer = clock;
								playOver = createSpirit(typeStatic, "YouWin", 10, sceneHeight, 0);
								sfxrPlayBgm(playOver->model->bgm, playOver->model->bgmLength, 0);
								playOver->rect.x = (float)(sceneWidth - playOver->rect.w) / 2;
								setSpiritDestPos(playOver, (sceneWidth - playOver->rect.w) / 2, (sceneHeight - playOver->rect.h) / 2);
							}
							level++;
						}
					}
					break;
				}
				s = s->next;
			}

			// 命中后删除粒子
			if(hit)
			{
				//原地产生碎片
				RichTextChar ch = {'*', getCommonColorIndex(ccFragment)};
				createFragment(ch, p->rect.x, p->rect.y, 200, 0, 150 + rand() % 60);
				p = destroyParticle(ps, p);
			}
			else
			{
				p = p->next;
			}
		}
		ps = ps->next;
	}

	// Powerup到期
	if(player->pss->ptimer && clock > player->pss->ptimer)
	{
		setWeapon(player->pss, player->pss->basic, 0);
	}
}

void gameover()
{
    // Game Over
    player->life = 0;
    playOver = createSpirit(typeStatic, "GameOver", 10, sceneHeight, 0);
	sfxrPlayBgm(playOver->model->bgm, playOver->model->bgmLength, 0);
    playOver->rect.x = (float)(sceneWidth - playOver->rect.w) / 2;
    setSpiritDestPos(playOver, (sceneWidth - playOver->rect.w) / 2, (sceneHeight - playOver->rect.h) / 2);
    breakSpiritToFragments(player);
    destroySpirit(player);
    player = 0;
    endTimer = clock;
	sfxrExplosion(0.5f);
}

void defend()
{
	if(!player)
	{
		return;
	}

	Spirit *s = list;
	while(s)
	{
		if(s->type != typeEnemy)
		{
			s = s->next;
			continue;
		}

		// 降低命中区域到heart
		Rect heart = {player->rect.x + player->rect.w / 2, player->rect.y + player->rect.h / 2, 1, 1};
		Rect temp = intersectRect(s->rect, heart);

		// 和敌机碰撞检测
		if(!isRectEmpty(temp) && intersectGraph(s->model->images[s->model->imageIndex], (int)(temp.x - s->rect.x), (int)(temp.y - s->rect.y),
			player->model->images[player->model->imageIndex], (int)(temp.x - player->rect.x), (int)(temp.y - player->rect.y),
			temp.w, temp.h))
		{
            if(clock > clashTimer)
            {
                clashTimer = ROUNDBEAT(clock + BEAT);
				sfxrHit(1);

                player->life -= s->lifemax;
				if(player->life <= 0)
				{
					gameover();
                    return;
				}
            }
		}


		ParticleSystem * ps = s->pss;
		while(ps)
		{
			if(!ps->hurt)
			{
				ps = ps->next;
				continue;
			}

			// 判断是否命中，命中后销毁粒子
			Particle * p = ps->particles;

			while(p)
			{
				bool hit = false;

				temp = intersectRect(p->rect, heart);
				if(!isRectEmpty(temp) && intersectGraph(ps->seed->images[ps->seed->imageIndex], (int)(temp.x - p->rect.x), (int)(temp.y - p->rect.y),
					player->model->images[player->model->imageIndex], (int)(temp.x - player->rect.x), (int)(temp.y - player->rect.y),
					temp.w, temp.h))
				{
					hit = true;
					player->life -= ps->hurt;
					if(player->life <= 0)
					{
                        gameover();
                        return;
					}
					else
					{
						sfxrHit(0);
					}
				}

				// 命中后删除粒子
				if(hit && !ps->missle)
				{
					p = destroyParticle(ps, p);
				}
				else
				{
					p = p->next;
				}
			}
			ps = ps->next;
		}
		s = s->next;
	}
}

void drawScene()
{
	bool fragDrawn = false;

	Spirit *s = list;

	while(s)
	{
		if(s->z == 0 && !fragDrawn) // 碎片在Z序0和1之间绘制
		{
			drawFragments();
			fragDrawn = true;
		}

		drawGraph(&s->model->images[s->model->imageIndex], (int)(s->rect.x + 0.5f), (int)(s->rect.y + 0.5f));

		ParticleSystem * ps = s->pss;
		while(ps)
		{
			Particle * p = ps->particles;
			while(p)
			{
				drawGraph(&ps->seed->images[ps->seed->imageIndex], (int)(p->rect.x + 0.5f), (int)(p->rect.y + 0.5f));
				p = p->next;
			}
			ps = ps->next;
		}
		s = s->next;
	}
}

void updateStatus(int* state)
{
	const int lifeline = 10;
	char status[64];
	int colorIndex = getCommonColorIndex(ccSelf);
	const char* playerface[6] = {"_Orz_", "(-_-)", "(O_O)", "(@_@)", "(^_^)", "(^o^)"};
	
	strcpy(status, playerface[player ? (player->life - 1) * 5 / player->lifemax + 1 : 0]);

	int life = player ? (player->life * lifeline / player->lifemax) : 0;
	int i;
	for(i = 0; i < lifeline; i++)
	{
		status[5 + i] = i < life ? '>':'-';
	}
	status[5 + i] = '\0';
	drawText(status, 0, 0, colorIndex);

	sprintf(status, "Lv.%d", level + 1);
	drawText(status, lifeline + 8, 0, colorIndex);

	colorIndex = getCommonColorIndex(ccEnemy);
	if(!playAgain)
	{
		life = enemy ? (enemy->life * lifeline / enemy->lifemax) : 0;
		for(i = 0; i < lifeline; i++)
		{
			status[lifeline - i - 1] = i < life ? '<':'-';
		}
		status[i] = '\0';
		strcat(status, "[*_*]");
		drawText(status, sceneWidth - (int)strlen(status), 0, colorIndex);
	}
	else
	{
		strcpy(status, "xingware");
		drawText(status, sceneWidth - (int)strlen(status), 0, colorIndex);
	}

	// 统计所有物体数目
	int items = 0;
	Spirit *s = list;
	while(s)
	{
		items++;
		ParticleSystem * ps = s->pss;
		while(ps)
		{
			Particle * p = ps->particles;
			while(p)
			{
				items++;
				p = p->next;
			}
			ps = ps->next;
		}
		s = s->next;
	}
	Fragment *f = frags;
	while(f)
	{
		items++;
		f = f->next;
	}
	sprintf(status, "%d items", items);

	colorIndex = getCommonColorIndex(ccText);

	// 显示游戏时长
	int elasped = (int)(playOver ? (endTimer - startTimer) : (clock - startTimer)) / 1000;
	sprintf(status, "%02d:%02d", elasped / 60, elasped % 60);
	if(playOver)
	{
		if(strcmp(playOver->model->name, "YouWin") == 0)
		{
			*state = elasped;
		}
		else
		{
			*state = -elasped;
		}
	}
	else
	{
		*state = 0;
	}

	drawText(status, sceneWidth / 2 - 2, 0, colorIndex);
}

// 每40ms调用一次
RichTextChar * updateScene(int64_t c, int x, int y, int flags, uint8_t* pcm, int* pcmLen, int* button, int* state)
{
	clock = c;

	clearScene();

	march();

	onTouch(x, y, flags, button);

	stepScene();

	checkFragments();

	moveCamera();

	fight();

	defend();

	drawScene();

	updateStatus(state);

	sfxrLoop(clock);

	sfxrGetBuffer(c, pcm, pcmLen);

	return scene;
}

#include "sfxr_soundeffects.h"
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#if INCLUDE_WAV_EXPORT
#include <stdarg.h>
#endif

enum
{
	SAMPLE_RATE = 44100,
	ENV_STAGES = sizeof(((sfxr_Model*)0)->env_length) / sizeof(int)
};

#define nullptr 0L

#define rnd(n) (rand()%(n+1))
static float frnd(float range)
{
	return (float)rnd(10000)/10000*range;
}

int sfxr_ModelInit(sfxr_Model * model, sfxr_Settings const* settings)
{
	if(model == 0L || settings == 0L) return -1;

	sfxr_Settings maker;
	memcpy(&maker, settings, sizeof(sfxr_Settings));
	//sfxr_ReadableToInternal(&maker, settings);

	memset(model, 0, sizeof(*model));

	model->volume						= maker.volume;
	model->wave_type					= maker.wave_type;
	model->frequency.base				= maker.frequency.baseHz;
	model->frequency.limit				= maker.frequency.limitHz;
	model->frequency.slide				= maker.frequency.slideOctaves_s;
	model->envelope.punch				= maker.envelope.punchPercent;
	model->highPassFilter.frequency		= maker.highPassFilter.cutoffFrequencyHz;
	model->lowPassFilter.frequency		= maker.lowPassFilter.cutoffFrequencyHz;
	model->flanger.offset				= maker.flanger.offsetMs_sec;
	model->duty.cycle					= maker.duty.cyclePercent;
	model->arpeggiation.speed			= maker.arpeggiation.speedSec;

	model->fmaxperiod= 100.0/(maker.frequency.limitHz*maker.frequency.limitHz+0.001);
	model->fdslide= -powf((double)maker.frequency.slideOctaves_s2, 3.0)*0.000001;
	model->square_duty= 0.5f-model->duty.cycle*0.5f;
	model->square_slide= -maker.duty.sweepPercent_sec*0.00005f;
	if(maker.arpeggiation.frequencySemitones>= 0.0f)
		model->arp_mod= 1.0f-powf((double)maker.arpeggiation.frequencySemitones, 2.0)*0.9;
	else
		model->arp_mod= 1.0f+powf((double)maker.arpeggiation.frequencySemitones, 2.0)*10.0;

	// reset filter
	float fltw= powf(model->lowPassFilter.frequency, 3.0f)*0.1f;
	model->fltw_d= 1.0f+maker.lowPassFilter.cuttofSweep_sec*0.0001f;
	model->fltdmp= 5.0f/(1.0f+powf(maker.lowPassFilter.resonancePercent, 2.0f)*20.0f)*(0.01f+fltw);
	if(model->fltdmp>0.8f) model->fltdmp= 0.8f;

	// reset vibrato
	model->vib_speed= powf(maker.vibrato.speedHz, 2.0f)*0.01f;
	model->vib_amp= maker.vibrato.strengthPercent*0.5f;
	// reset envelope
	model->env_length[0]= (int)(maker.envelope.attackSec*maker.envelope.attackSec*100000.0f);
	model->env_length[1]= (int)(maker.envelope.sustainSec*maker.envelope.sustainSec*100000.0f);
	model->env_length[2]= (int)(maker.envelope.decaySec*maker.envelope.decaySec*100000.0f);

	model->fdphase= powf(maker.flanger.sweepMs_sec2, 2.0f)*1.0f;
	if(maker.flanger.sweepMs_sec2<0.0f) model->fdphase= -model->fdphase;

	model->rep_limit= (int)(powf(1.0f-maker.retrigger.rateHz, 2.0f)*20000+32);
	if(maker.retrigger.rateHz== 0.0f)
		model->rep_limit= 0;

	return 0;
}

int sfxr_DataReset(sfxr_Data * data);

int sfxr_DataInit(sfxr_Data * data, sfxr_Model const* model)
{
	if(data == 0L || model == 0L) return -1;

	data->phase= 0;
	data->model = model;
	data->playing_sample = model->frequency.base > 0;

	sfxr_DataReset(data);

	// reset filter
	data->fltp= 0.0f;
	data->fltdp= 0.0f;
	data->fltw= pow(model->lowPassFilter.frequency, 3.0f)*0.1f;
	data->fltphp= 0.0f;
	data->flthp= pow(model->highPassFilter.frequency, 2.0f)*0.1f;
	// reset vibrato
	data->vib_phase= 0.0f;
	// reset envelope
	data->env_vol= 0.0f;
	data->env_stage= 0;
	data->env_time= 0;

	data->fphase= pow(model->flanger.offset, 2.0f)*1020.0f;
	if(model->flanger.offset<0.0f) data->fphase= -data->fphase;

	data->iphase= abs((int)data->fphase);
	data->ipp= 0;
	memset(data->phaser_buffer, 0, sizeof(data->phaser_buffer));

	for(int i= 0;i<32;i++)
		data->noise_buffer[i]= frnd(2.0f)-1.0f;

	data->rep_time= 0;

	return 0;
}


int sfxr_DataReset(sfxr_Data * data)
{
	if(data == 0L) return -1;

	data->fperiod= 100.0/(data->model->frequency.base*data->model->frequency.base+0.001);
	data->period= (int)data->fperiod;
	data->fslide= 1.0-pow((double)data->model->frequency.slide, 3.0)*0.01;
	data->square_duty= 0.5f-data->model->duty.cycle*0.5f;

	data->arp_time= 0;
	data->arp_limit= (int)(pow(1.0f-data->model->arpeggiation.speed, 2.0f)*20000+32);
	if(data->model->arpeggiation.speed== 1.0f)
		data->arp_limit= 0;

	return 0;
}

int sfxr_DataSynthSample(sfxr_Data * data, int length, float* buffer)
{
	if(data == 0L || data->model == 0L || buffer == 0L) return -1;
	sfxr_Model const* model = data->model;

	int i;
	for(i= 0;i<length;i++)
	{
		if(!data->playing_sample)
			break;

		data->rep_time++;
		if(model->rep_limit!= 0 && data->rep_time>= model->rep_limit)
		{
			data->rep_time= 0;
			sfxr_DataReset(data);
		}

		// frequency envelopes/arpeggios
		data->arp_time++;
		if(data->arp_limit!= 0 && data->arp_time>= data->arp_limit)
		{
			data->arp_limit= 0;
			data->fperiod*= model->arp_mod;
		}
		data->fslide+= model->fdslide;
		data->fperiod*= data->fslide;
		if(data->fperiod>model->fmaxperiod)
		{
			data->fperiod= model->fmaxperiod;
			if(model->frequency.limit>0.0f)
				data->playing_sample= 0;
		}
		float rfperiod= data->fperiod;
		if(model->vib_amp>0.0f)
		{
			data->vib_phase+= model->vib_speed;
			rfperiod= data->fperiod*(1.0f+sinf(data->vib_phase)*model->vib_amp);
		}
		data->period= (int)rfperiod;
		if(data->period<8) data->period= 8;
		data->square_duty+= model->square_slide;
		if(data->square_duty<0.0f) data->square_duty= 0.0f;
		if(data->square_duty>0.5f) data->square_duty= 0.5f;
		// volume envelope
		data->env_time++;
		if(data->env_time>model->env_length[data->env_stage])
		{
			data->env_time= 0;
			data->env_stage++;
			if(data->env_stage== 3)
				data->playing_sample= 0;
		}
		if(data->env_stage== 0)
			data->env_vol= (float)data->env_time/model->env_length[0];
		if(data->env_stage== 1)
			data->env_vol= 1.0f+pow(1.0f-(float)data->env_time/model->env_length[1], 1.0f)*2.0f*model->envelope.punch;
		if(data->env_stage== 2)
			data->env_vol= 1.0f-(float)data->env_time/model->env_length[2];

		// phaser step
		data->fphase+= model->fdphase;
		data->iphase= abs((int)data->fphase);
		if(data->iphase>1023) data->iphase= 1023;

		if(model->flthp_d!= 0.0f)
		{
			data->flthp*= model->flthp_d;
			if(data->flthp<0.00001f) data->flthp= 0.00001f;
			if(data->flthp>0.1f) data->flthp= 0.1f;
		}

		float ssample= 0.0f;
		for(int si= 0;si<8;si++) // 8x supersampling
		{
			float sample= 0.0f;
			data->phase++;
			if(data->phase>= data->period)
			{
//				phase= 0;
				data->phase%= data->period;
				if(model->wave_type== 3)
					for(int noise= 0;noise<32;noise++)
						data->noise_buffer[noise]= frnd(2.0f)-1.0f;
			}
			// base waveform
			float fp= (float)data->phase/data->period;
			switch(model->wave_type)
			{
			case sfxr_Square: // square
				if(fp<model->square_duty)
					sample= 0.5f;
				else
					sample= -0.5f;
				break;
			case sfxr_Sawtooth: // sawtooth
				sample= 1.0f-fp*2;
				break;
			case sfxr_Sine: // sine
				sample= (float)sinf(fp*2*3.14159265358f);
				break;
			default: // noise
				sample= data->noise_buffer[data->phase*32/data->period];
				break;
			}
			// lp filter
			float pp= data->fltp;
			data->fltw*= model->fltw_d;
			if(data->fltw<0.0f) data->fltw= 0.0f;
			if(data->fltw>0.1f) data->fltw= 0.1f;
			if(model->lowPassFilter.frequency!= 1.0f)
			{
				data->fltdp+= (sample-data->fltp)*data->fltw;
				data->fltdp-= data->fltdp*model->fltdmp;
			}
			else
			{
				data->fltp= sample;
				data->fltdp= 0.0f;
			}
			data->fltp+= data->fltdp;
			// hp filter
			data->fltphp+= data->fltp-pp;
			data->fltphp-= data->fltphp*data->flthp;
			sample= data->fltphp;
			// phaser
			data->phaser_buffer[data->ipp&1023]= sample;
			sample+= data->phaser_buffer[(data->ipp-data->iphase+1024)&1023];
			data->ipp= (data->ipp+1)&1023;
			// final accumulation and envelope application
			ssample+= sample*data->env_vol;
		}
		ssample= ssample * 0.125f * model->volume;

		if(ssample>1.0f) ssample= 1.0f;
		if(ssample<-1.0f) ssample= -1.0f;
		*buffer++= ssample;
	}

	return i;
}

int sfxr_ComputeRemainingSamples(sfxr_Data const* __restrict data)
{
	if (data == 0L || data->model == 0L) return -1;
	if (data->env_stage >= ENV_STAGES) return 0;

	sfxr_Model const* __restrict model = data->model;

	int playing_sample = data->playing_sample;
	int arp_limit = data->arp_limit;
	int rep_time = data->rep_time;
	int arp_time = data->arp_time;
	double fperiod = data->fperiod;
	double fslide = data->fslide;

	// add 1 to env_length at each step here b/c when sampling we use > not >=.

	size_t cur_env_elapsed = data->env_time;
	for (int i = 0; i < data->env_stage; ++i)
	{
		cur_env_elapsed += model->env_length[i] + 1;
	}

	size_t limits[4];
	size_t max_env_remaining = ((size_t)model->env_length[0] + model->env_length[1] + model->env_length[2] + 3) - cur_env_elapsed;

	// 安全限制：最大样本数（10秒的音频，防止无限循环）
	const size_t MAX_SAMPLES = SAMPLE_RATE * 1;

	size_t i = 0;
	int iterations = 0;  // 防止无限循环的迭代计数器
	while (playing_sample && i < max_env_remaining && i < MAX_SAMPLES)
	{
		// 防止无限循环的安全检查
		if (++iterations > 1000) {
			break;
		}

		limits[0] = max_env_remaining - i;
		limits[1] = model->rep_limit == 0 ? ~(size_t)0 : (size_t)(model->rep_limit - rep_time);
		limits[2] = arp_limit == 0 ? ~(size_t)0 : (size_t)(arp_limit - arp_time);

		// which limit will we hit first?
		int which = limits[0] < limits[1] ? 0 : 1;
		which = limits[which] < limits[2] ? which : 2;

		if (model->fdslide <= 0 && fslide <= 1)
			limits[3] = ~(size_t)0;
		else
		{
			// todo: find a faster way
									// 限制循环次数，防止无限循环
			size_t slide_limit = limits[which] < MAX_SAMPLES ? limits[which] : MAX_SAMPLES;
			for (limits[3] = 0; limits[3] < slide_limit; ++limits[3])
			{
				fslide += model->fdslide;
				fperiod *= fslide;
				if (fperiod > model->fmaxperiod)
					break;
			}
		}

		which = limits[which] <= limits[3] ? which : 3;

		i += limits[which];
		rep_time += limits[which];
		arp_time += limits[which];

		switch (which)
		{
		default:
			return i;
		case 1:
		{
			rep_time = 0;

			fperiod = 100.0 / (model->frequency.base * model->frequency.base + 0.001);
			fslide = 1.0f - powf((double)model->frequency.slide, 3.0) * 0.01;

			arp_time = 0;
			arp_limit = (int)(powf(1.0f - model->arpeggiation.speed, 2.0f) * 20000 + 32);
			if (model->arpeggiation.speed == 1.0f)
				arp_limit = 0;
		} break;
		case 2:
		{
			arp_limit = 0;
			fperiod *= model->arp_mod;
		} break;
		case 3:
		{
			fperiod = model->fmaxperiod;
			if (model->frequency.limit > 0.0f)
				return i;
		} break;
		}
	}

	return i;
}

// change frequency of an active note (for continuous playback)
// baseHz: normalized baseHz (0.0-1.0), 0 means stop playback
// slide_speed: slide speed for portamento effect
void sfxr_ChangeFrequency(sfxr_Data * data, float baseHz)
{
    if(data == 0L || data->model == 0L) return;
    
    // baseHz == 0 means stop playback
    if(baseHz <= 0.0f) {
        data->playing_sample = 0;
        return;
    }

	data->model->frequency.base = baseHz;
	data->playing_sample = 1;
	data->env_stage = 0;
	sfxr_DataReset(data);
}

int sfxr_Downsample(float * dst, int dst_length, float* src, int src_length, int dst_sample_rate, int src_sample_rate)
{
	if(dst == 0 || src == 0) return -1;

	if(dst_sample_rate == src_sample_rate)
	{
		if(src == dst) return 0;
		int cpy = dst_length < src_length? dst_length : src_length;
		memcpy(dst, src, cpy*sizeof(float));
		return cpy;
	}

	float ratio =  src_sample_rate / (float)dst_sample_rate;
	float counter = -ratio;
	float accumulator = 0.f;
	int   denominator = 0;

	int write = 0;
	for(int read = 0; read < src_length && write < dst_length; ++read)
	{
		accumulator += src[read];
		denominator += 1;

		if((counter += 1) > ratio)
		{
			dst[write++] = accumulator / denominator;

			counter    -= ratio;
			denominator = 0;
			accumulator = 0;
		}
	}

// clear out tail
	int padded = (write + 255) & 0xFFFFFFF0;

	memset(&dst[write], 0, (padded-write)*sizeof(float));
	return padded;
}

int sfxr_Quantize8(unsigned char * dst, float* src, int length)
{
	if(dst == 0 || src == 0) return -1;

	for(int i = 0; i < length; ++i)
		dst[i] = src[i] *127 + 128;

	return length;
}

int sfxr_Quantize16(unsigned short * dst, float* src, int length)
{
	if(dst == 0 || src == 0) return -1;

	for(int i = 0; i < length; ++i)
		dst[i] = src[i] * 32000;

	return length;
}

int sfxr_Init(sfxr_Settings * dst)
{
	if(!dst) return -1;
	memset(dst, 0, sizeof(*dst));

	dst->volume = 1;
	dst->envelope.sustainSec = 0.3f;
	dst->envelope.decaySec = 0.4f;

	dst->frequency.baseHz = 0.3f;

	dst->lowPassFilter.cutoffFrequencyHz = 1.f;

	return 0;
}


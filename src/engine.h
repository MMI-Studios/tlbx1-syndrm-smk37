/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef SYNDRM_ENGINE_H
#define SYNDRM_ENGINE_H
#include <stdint.h>
#include "sample_bank_info.h"
#define FE_RATE 44100
/* Fourteen lanes: seven synthesized drums (kick, snare, clap, hat, perc 1,
 * perc 2, crash) and seven sample players. Every lane has the same fourteen
 * parameter kinds; continuous values are normalized 0-1 in 1/200 steps. */
#define SD_LANES 14u
#define SD_SYNTH 7u
#define SD_SAMPLES 7u
#define SD_KINDS 14u
#define FE_COUNT (SD_LANES*SD_KINDS)
#define SD_STEPS 128u
#define SD_QUANT 200.0f
#define SD_KS_LINE 1024u
enum {SK_V0,SK_V1,SK_V2,SK_V3,SK_V4,SK_LEVEL,SK_PROB,SK_ON,SK_FTYPE,SK_CUTOFF,SK_RES,SK_PRE,SK_GROUP,SK_CUTBY};
enum {SL_KICK,SL_SNARE,SL_CLAP,SL_HAT,SL_PERC1,SL_PERC2,SL_CRASH,SL_SAMPLE};
#define SD_P(lane,kind) ((lane)*SD_KINDS+(kind))
/* Kinds a sequencer step can lock on any lane (desktop step overrides; on a
 * sample lane SK_V4 is SAMPLE, so a step can play another sound):
 * voice knobs, level, filter type/cutoff/resonance and pre/post drive. */
#define SD_LOCKABLE ((1u<<SK_V0)|(1u<<SK_V1)|(1u<<SK_V2)|(1u<<SK_V3)|(1u<<SK_V4)|(1u<<SK_LEVEL)|(1u<<SK_FTYPE)|(1u<<SK_CUTOFF)|(1u<<SK_RES)|(1u<<SK_PRE))
typedef struct {const char *label;float lo,hi,initial;unsigned discrete;} me_param;
extern const me_param me_params[FE_COUNT];
extern const char *const sd_lane_names[SD_LANES];
const char *sd_kind_label(unsigned lane,unsigned kind);
/* A sample slot: mono audio in flash or RAM: 16-bit PCM, 12-bit PCM (two samples
 * packed in three bytes, little-endian), 8-bit signed PCM, or 4-bit IMA ADPCM
 * (bits 4: blocks of 256 frames, 132 bytes each; see tools/sample_bank.py). Empty slots (frames 0) are
 * silent. A sample lane's SAMPLE knob (SK_V4) picks a sound from the built-in
 * bank (1..SB_COUNT, 0 empty). */
typedef struct {const void *data;uint32_t frames,rate;unsigned bits;float gain;} sd_sample;
typedef struct {float ladder[4],ic1,ic2;} sd_filter;
typedef struct {
 float env,aux,phase,mphase,vel,pos,hpx,hpy,peak;
 float ph[6],mph[6],burst[4];
 unsigned attack,count,live;
 sd_filter f;
 sd_sample smp;          /* sample lanes: the sound this hit plays */
 int32_t ad_pred;uint32_t ad_frame;unsigned ad_index;float ad_s0,ad_s1; /* ADPCM decoder */
} sd_lane;
typedef struct {
 float param[FE_COUNT],tempo;
 sd_lane lane[SD_LANES];
 float ks[SD_KS_LINE];unsigned ks_len,ks_pos;
 unsigned rng;
 sd_sample sample[SD_SAMPLES];
 /* Step locks in effect for each lane (a locked SAMPLE picks the sound of that hit): they replace the lane's knob
 * values from its trigger until its next trigger. */
 float lock[SD_LANES][SD_KINDS];uint16_t locked[SD_LANES];
 /* Vintage sample playback: no interpolation between frames (sample-and-hold,
  * as on the SP-1200 and Amiga), so pitched sounds alias and crunch. */
 unsigned vintage;
} fe_engine;
void fe_init(fe_engine*);
int fe_set(fe_engine*,unsigned,float);
/* Trigger a lane at velocity 1-127, applying cut groups first. */
void fe_hit(fe_engine*,unsigned lane,unsigned velocity);
/* Trigger several lanes on one step: cuts from all of them apply first. */
void fe_hits(fe_engine*,const uint8_t velocity[SD_LANES]);
/* Set the locks a lane uses for its next trigger (call before fe_hit or
 * fe_hits; mask 0 restores the knob values). Only SD_LOCKABLE kinds are taken;
 * values are clamped and quantized like fe_set. Returns 0 for a lane past 14. */
int fe_lock(fe_engine*,unsigned lane,unsigned mask,const float *value);
void fe_release(fe_engine*);
void fe_render(fe_engine*,int32_t*,unsigned);
unsigned fe_count(const fe_engine*);
int fe_sample_set(fe_engine*,unsigned slot,const int16_t*,uint32_t frames,uint32_t rate);
int fe_sample_set_packed(fe_engine*,unsigned slot,const uint8_t*,uint32_t frames,uint32_t rate,unsigned bits,float gain);
float fe_sample_at(const sd_sample*,uint32_t frame); /* PCM formats only */
/* Sum of every decoded frame as int16 (mod 2^32), for checking ADPCM data. */
uint32_t fe_adpcm_check(const sd_sample*);
unsigned fe_samples_loaded(const fe_engine*);
uint32_t fe_sample_bytes(const fe_engine*);
float fe_wave(unsigned,float);
void fe_worker_hooks(int (*)(void (*)(void*),void*),int (*)(void));
unsigned fe_worker_stats(unsigned);
#endif

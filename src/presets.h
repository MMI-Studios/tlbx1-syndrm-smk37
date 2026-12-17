/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef SYNDRM_PRESETS_H
#define SYNDRM_PRESETS_H
#include "engine.h"
#define FP_COUNT 64
extern const char*const fp_names[FP_COUNT];
/* Factory 1: sixteen synth kits (sound only; the sequence and the sample lanes'
 * sounds are kept). Factories 2-4: Industrial, Ambient and Techno/Trance kits,
 * each with an eight-bar, 128-step groove on all fourteen lanes, a sample kit
 * for lanes 8-14, step locks and its song tempo. */
void fp_load(fe_engine*,unsigned);
const uint8_t *fp_sequence(unsigned);
void fp_unpack(unsigned,uint8_t steps[SD_LANES][SD_STEPS]);
unsigned fp_tempo(unsigned);
/* Sample kit (0-based) a factory groove loads into lanes 8-14, or -1 (Factory 1). */
int fp_kit(unsigned);
/* Step locks of a factory groove: count, and triples of step, lane<<4|kind and
 * value (0 for patches without a groove). */
unsigned fp_locks(unsigned,const uint8_t (**)[3]);
#endif

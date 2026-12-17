/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef SYNDRM_EFFECTS_H
#define SYNDRM_EFFECTS_H
#include <stdint.h>
enum {VF_DIST,VF_CHORUS,VF_DELAY,VF_REVERB,VF_LEVEL,VF_PAN,VF_GLIDE,VF_FX_COUNT};
void vf_fx_init(void);
int vf_fx_get(unsigned);
int vf_fx_set(unsigned,int);
void vf_fx_process(int32_t *,unsigned,unsigned);
#endif

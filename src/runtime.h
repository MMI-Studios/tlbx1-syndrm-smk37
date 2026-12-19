/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef SYNDRM_RUNTIME_H
#define SYNDRM_RUNTIME_H
#include "display.h"
#include "engine.h"
#include "effects.h"
void af_init(void);
void device_reset(void);
int device_valid(unsigned,unsigned);
void af_render_q15(int32_t *,unsigned);
void af_render(unsigned);
float *af_output(void);
void af_button(unsigned,int,unsigned);
void af_pad(unsigned,int);
void af_key(unsigned,unsigned);
void af_encoder(unsigned,int);
void af_fader(unsigned,unsigned);
void af_wheel(unsigned,int);
void af_midi(unsigned,unsigned,unsigned);
unsigned af_midi_channel(void); /* 0-15: USB MIDI send channel */
int af_octave(void);
void af_release(void);
void af_draw(void);
unsigned af_pad_lights(unsigned);
unsigned af_button_lights(void);
void af_hardware_metrics(unsigned,unsigned);
void af_hardware_profile(unsigned,unsigned,unsigned);
void af_hardware_worker(unsigned,unsigned,unsigned);
void af_hardware_overload(const uint32_t*);
unsigned af_voice_count(void);
unsigned af_control_get(unsigned);
const int16_t *af_visual_data(void);
const uint16_t *af_visual_bins(void);
float vf_get(unsigned);
int vf_set(unsigned,float);
unsigned vf_step(unsigned);
int vf_set_step(unsigned,unsigned);
unsigned vf_lock_count(void);
unsigned vf_lock(unsigned);
int vf_set_lock(unsigned step,unsigned lane,unsigned kind,unsigned raw);
void vf_clear_locks(void);
int vf_kit_load(unsigned);
unsigned vf_kit(void);
unsigned vf_setting(unsigned);
int vf_set_setting(unsigned,unsigned);
unsigned vf_preset_count(void);
const char *vf_preset_name(unsigned);
int vf_preset_load(unsigned);
unsigned vf_preset_loaded(void);
#endif

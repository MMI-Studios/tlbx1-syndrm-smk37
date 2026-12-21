/* SPDX-License-Identifier: GPL-3.0-only */
#include "runtime.h"
#ifndef TLBX_VERSION
#define TLBX_VERSION "DEV"
#endif
#include "presets.h"
#include "patch.h"
#include "samples.h"
#include "../vendor/tlbx-display/visual.h"
void af_visual_reset(void);void af_visual_capture(const int32_t*,unsigned);void af_visual_prepare(unsigned);
static fe_engine engine;
#ifdef AF_HARDWARE
/* Sample assignments cache a pointer. Refresh the affected lanes while
 * rendering is paused, including voices triggered by sample locks. */
void sd_refresh_sound(unsigned index){
 for(unsigned lane=SD_SYNTH;lane<SD_LANES;lane++){
  unsigned p=SD_P(lane,SK_V4);
  engine.lane[lane].live=0;
  if((unsigned)engine.param[p]==index){
   engine.sample[lane-SD_SYNTH].frames=0;
   fe_set(&engine,p,engine.param[p]);
  }
 }
}
#endif
/* Sequencer: one velocity byte per lane and step (0 = off). */
static uint8_t steps[SD_LANES][SD_STEPS];
/* Parameter locks on synth-lane steps, kept as a short unordered list so RAM
 * stays small: step, lane (high nibble) and kind (low nibble), and the value as
 * a whole number for switches or in 1/200 steps for continuous knobs. */
#define SD_LOCKS 512u
static uint8_t lock_step[SD_LOCKS],lock_key[SD_LOCKS],lock_value[SD_LOCKS];
static unsigned lock_count;
static uint8_t lock_bits[SD_LANES][SD_STEPS/8]; /* steps with at least one lock */
static unsigned view,bank,page,shift,buttons,pads,playing,position,elapsed,tempo=120,master=90,lane,editpad=16,global,visual,preset,loaded,dirty,mask,flash,flash_at;
static unsigned metrics[3],profile[3],worker[3],overload[8],hw,clock_ms;
static int octave;
static float output[512];
static unsigned rng=0x773355,shift_used,release_off,kit;
static const char*fxnames[7]={"DISTORTION","CHORUS","DELAY SEND","REVERB SEND","TRACK LEVEL","TRACK PAN","GLIDE"};
enum {V_PATCH=9,V_CONFIRM=10,V_LANES=12,V_PADS=13,V_G8=14,V_GRAIN=15,V_BUS=16};
static unsigned clock_wait;
#include "g8.inc"
#include "granulator.inc"
int device_valid(unsigned i,unsigned v){
 return i<68?g8_valid(i,v):gr_valid(i-68,v);
}
void device_reset(void){devices_reset();}

#define MASK_DEFAULT ((1u<<SK_V0)|(1u<<SK_V1)|(1u<<SK_V2)|(1u<<SK_V3)|(1u<<SK_V4)|(1u<<SK_CUTOFF)|(1u<<SK_RES))
static unsigned rand32(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
/* Keys and MIDI notes: C3 (48) plays lane 1 (kick) up to C#4 (61) for lane 14;
 * the fourteen-lane map repeats every fourteen semitones in both directions. */
static unsigned note_lane(int n){int x=(n-48)%14;return (unsigned)(x<0?x+14:x);}
static void hit(unsigned l,unsigned v){fe_lock(&engine,l,0,0);fe_hit(&engine,l,v);flash|=1u<<l;flash_at=clock_ms;}
/* Sample kits: one built-in sound per sample lane (SAMPLE knob of lanes 8-14). */
static void kit_apply(unsigned k){const uint8_t*s=sb_kit(k);if(!s)return;kit=k;for(unsigned i=0;i<SD_SAMPLES;i++)fe_set(&engine,SD_P(SD_SYNTH+i,SK_V4),s[i]);}
int vf_kit_load(unsigned k){if(k>=SB_KITS)return 0;kit_apply(k);dirty=1;return 1;}
unsigned vf_kit(void){return kit;}
static float lock_decode(unsigned p,unsigned raw){return me_params[p].discrete?(float)raw:raw/SD_QUANT;}
static unsigned lock_encode(unsigned p,float v){return me_params[p].discrete?(unsigned)(v+.5f):(unsigned)(v*SD_QUANT+.5f);}
static int lock_find(unsigned s,unsigned l,unsigned k){unsigned key=l<<4|k;for(unsigned i=0;i<lock_count;i++)if(lock_step[i]==s&&lock_key[i]==key)return (int)i;return -1;}
static void lock_mark(unsigned s,unsigned l){unsigned any=0;for(unsigned i=0;i<lock_count;i++)if(lock_step[i]==s&&lock_key[i]>>4==l){any=1;break;}if(any)lock_bits[l][s>>3]|=(uint8_t)(1u<<(s&7));else lock_bits[l][s>>3]&=(uint8_t)~(1u<<(s&7));}
static unsigned step_locked(unsigned l,unsigned s){return l<SD_LANES&&(lock_bits[l][s>>3]>>(s&7)&1u);}
/* Set (raw < 256) or remove (raw 256) one lock; fails when the list is full or
 * the lane, kind or value is not lockable. */
static int lock_set(unsigned s,unsigned l,unsigned k,unsigned raw){if(s>=SD_STEPS||l>=SD_LANES||k>=SD_KINDS||!(SD_LOCKABLE>>k&1u))return 0;int i=lock_find(s,l,k);
 if(raw>255){if(i>=0){--lock_count;lock_step[i]=lock_step[lock_count];lock_key[i]=lock_key[lock_count];lock_value[i]=lock_value[lock_count];lock_mark(s,l);}return 1;}
 unsigned p=SD_P(l,k);float v=lock_decode(p,raw);if(v<me_params[p].lo||v>me_params[p].hi)return 0;
 if(i<0){if(lock_count>=SD_LOCKS)return 0;i=(int)lock_count++;lock_step[i]=(uint8_t)s;lock_key[i]=(uint8_t)(l<<4|k);}lock_value[i]=(uint8_t)raw;lock_mark(s,l);return 1;}
static void lock_clear_step(unsigned s,unsigned l){for(unsigned i=lock_count;i--;)if(lock_step[i]==s&&lock_key[i]>>4==l){--lock_count;lock_step[i]=lock_step[lock_count];lock_key[i]=lock_key[lock_count];lock_value[i]=lock_value[lock_count];}if(l<SD_LANES)lock_mark(s,l);}
static void lock_clear_all(void){lock_count=0;for(unsigned l=0;l<SD_LANES;l++)for(unsigned i=0;i<SD_STEPS/8;i++)lock_bits[l][i]=0;}

void af_init(void){budget=12;devices_reset();fe_init(&engine);vf_fx_init();for(unsigned l=0;l<SD_LANES;l++)for(unsigned i=0;i<SD_STEPS;i++)steps[l][i]=0;lock_clear_all();release_off=0;mask=MASK_DEFAULT;view=V_HOME;bank=page=shift=buttons=pads=playing=position=elapsed=lane=global=visual=preset=loaded=dirty=flash=0;octave=0;tempo=120;master=90;editpad=16;af_visual_reset();af_patch_reset();kit_apply(0);}
void af_reset_controls(void){shift=buttons=pads=0;editpad=16;}
void af_release(void){gr_reset();playing=0;fe_release(&engine);}
void af_key(unsigned n,unsigned v){if(n>=128||!v)return;int note=(int)n+octave*12;hit(note_lane(note),v);}
/* USB MIDI device settings (Global MIDI page; not saved, defaults at power-on):
 * send CHANNEL 1-16, MIDI CLOCK (0 internal; 1 MIDI in: one sixteenth step per 6
 * incoming clock ticks, TEMPO measured per beat) and TRANSPORT (MIDI Start /
 * Continue / Stop drive the sequencer). Same behaviour as Animate. */
static unsigned midi_channel,midi_clock,midi_transport,clock_acc,clock_ticks;static uint32_t clock_now,clock_beat_at;
unsigned af_midi_channel(void){return midi_channel;}
int af_octave(void){return octave;}
static void seq_run(unsigned on,unsigned from_top){elapsed=0;if(on){playing=1;if(from_top)position=0;clock_wait=midi_clock;clock_acc=0;}else playing=0;}
static void realtime(unsigned st){
 if(st==0xF8u){if(!midi_clock)return;
  if(!clock_ticks)clock_beat_at=clock_now;
  if(++clock_ticks>24u){uint32_t span=clock_now-clock_beat_at;if(span){unsigned bpm=(FE_RATE*60u+span/2u)/span;if(bpm>=30u&&bpm<=300u)tempo=bpm;}clock_ticks=1;clock_beat_at=clock_now;}
  if(!playing)return;
  if(clock_wait){clock_wait=0;clock_acc=0;elapsed=0;return;}
  if((clock_acc+=4u)>=24u){clock_acc-=24u;elapsed=0;position=(position+1)%SD_STEPS;}
  return;}
 if(!midi_transport)return;
 if(st==0xFAu)seq_run(1,1);else if(st==0xFBu){if(!playing)seq_run(1,0);}else if(st==0xFCu&&playing)seq_run(0,0);}
void af_midi(unsigned status,unsigned n,unsigned v){if(status>=0xF8u){realtime(status);return;}if(n>=128||v>=128)return;switch(status&240){case 0x90:if(v)hit(note_lane((int)n),v);break;case 0xb0:if(n==120||n==123)af_release();break;}}
static void randomize(void){for(unsigned k=0;k<SD_KINDS;k++)if(mask&(1u<<k)){unsigned p=SD_P(lane,k);if(!me_params[p].label[0])continue;float v=me_params[p].lo+(me_params[p].hi-me_params[p].lo)*(rand32()&65535)/65535.f;fe_set(&engine,p,v);}dirty=1;}
static unsigned lock_kind(unsigned);
static unsigned param_index(unsigned k){if(k>=8)return FE_COUNT;if(view==V_SEQUENCE&&editpad<16){unsigned kind=lock_kind(k);return kind<SD_KINDS?SD_P(lane,kind):FE_COUNT;}if(view==V_SOUND||view==V_MASK){unsigned kind=bank?(k<6?SK_FTYPE+k:SD_KINDS):(k<5?k:k==5?SK_LEVEL:k==6?SK_PROB:SK_ON);if(kind>=SD_KINDS)return FE_COUNT;unsigned p=SD_P(lane,kind);return me_params[p].label[0]?p:FE_COUNT;}return FE_COUNT;}
/* Sequencer with a step pad held: K1-K7 lock what the Sound page shows on the
 * same knob in the current bank (lockable kinds only); K8 is step velocity. */
static unsigned lock_kind(unsigned k){if(k>=7)return SD_KINDS;unsigned kind=bank?(k<4?SK_FTYPE+k:SD_KINDS):(k<5?k:k==5?SK_LEVEL:SD_KINDS);return kind<SD_KINDS&&(SD_LOCKABLE>>kind&1u)&&me_params[SD_P(lane,kind)].label[0]?kind:SD_KINDS;}
static float lock_or_knob(unsigned s,unsigned l,unsigned k){int i=lock_find(s,l,k);unsigned p=SD_P(l,k);return i>=0?lock_decode(p,lock_value[i]):engine.param[p];}
static void change_lock(unsigned s,unsigned k,int d){unsigned kind=lock_kind(k);if(kind>=SD_KINDS)return;unsigned p=SD_P(lane,kind);const me_param*m=&me_params[p];float step=m->discrete?1:(shift?.005f:.01f),v=lock_or_knob(s,lane,kind)+d*step;v=v<m->lo?m->lo:v>m->hi?m->hi:v;lock_set(s,lane,kind,lock_encode(p,v));}
static void change(unsigned p,int d){if(p>=FE_COUNT)return;const me_param*m=&me_params[p];float step=m->discrete?1:(shift?.005f:.01f);float v=engine.param[p]+d*step;fe_set(&engine,p,v<m->lo?m->lo:v>m->hi?m->hi:v);dirty=1;}
/* Factory grooves (2-4) load their sample kit with smooth playback; Factory 1 kits
 * leave the sample lanes' sounds (SAMPLE knobs) and the playback mode as they are. */
static void load(void){unsigned transport=playing,vint=engine.vintage;float keep[SD_SAMPLES];for(unsigned i=0;i<SD_SAMPLES;i++)keep[i]=engine.param[SD_P(SD_SYNTH+i,SK_V4)];fp_load(&engine,preset);if(fp_kit(preset)>=0)kit_apply((unsigned)fp_kit(preset));else{for(unsigned i=0;i<SD_SAMPLES;i++)fe_set(&engine,SD_P(SD_SYNTH+i,SK_V4),keep[i]);engine.vintage=vint;}const uint8_t*phrase=fp_sequence(preset);if(phrase){fp_unpack(preset,steps);lock_clear_all();const uint8_t(*l)[3];unsigned n=fp_locks(preset,&l);for(unsigned i=0;i<n;i++)lock_set(l[i][0],l[i][1]>>4,l[i][1]&15u,l[i][2]);tempo=fp_tempo(preset);elapsed=position=0;clock_wait=midi_clock;clock_acc=0;}devices_reset();g8_factory(preset);playing=transport;loaded=preset;dirty=0;af_patch_origin(preset);}
static void select_lane(int d){lane=(unsigned)(((int)lane+d+(int)SD_LANES)%(int)SD_LANES);editpad=16;release_off=0;}
void af_button(unsigned b,int down,unsigned ms){(void)ms;if(b>=AC_BUTTON_COUNT)return;unsigned bit=1u<<b,old=buttons&bit;if(down)buttons|=bit;else buttons&=~bit;if(b==AC_SHIFT){shift=!!down;shift_used=0;return;}if(!down||old)return;if(shift)shift_used=1;
 if(view==V_SEQUENCE&&editpad<16&&!shift&&(b==AC_REC||b==AC_LEFT||b==AC_RIGHT)){if(b==AC_REC)lock_clear_step(page*16+editpad,lane);else bank^=1;release_off=0;return;}
 if(af_patch_button(&view,b,shift))return;
 if(view==V_CONFIRM&&(b==AC_PARA||b==AC_LEFT)){if(b==AC_PARA)load();view=V_PATCH;return;}
 if(b==AC_PLAY){playing=!playing;elapsed=position=0;}
 else if(b==AC_PARA){if(!shift){view=V_SOUND;bank=0;}}
 else if(b==AC_GLOBE){view=shift?V_HOME:view==V_GLOBAL?V_HOME:V_GLOBAL;global=0;}
 else if(b==AC_FX)view=shift?V_G8:V_FX;else if(b==AC_SEQ)view=V_SEQUENCE;
 else if(b==AC_PATCH&&!shift){if(view==V_PATCH)view=V_CONFIRM;else{view=V_PATCH;preset=loaded;af_patch_select(loaded);}}
 else if(b==AC_ARP&&shift)randomize();
 else if(b==AC_OCT_DOWN&&octave>-3)--octave;else if(b==AC_OCT_UP&&octave<3)++octave;
 else if(b==AC_LEFT||b==AC_RIGHT){unsigned d=b==AC_RIGHT?1:0;if(view==V_G8&&shift)g8_sel=(g8_sel+(d?16:48))%64;
 else if(view==V_FX||view==V_G8||view==V_GRAIN||view==V_BUS){
  view=d?(view==V_FX?V_G8:view==V_BUS?V_FX:view+1):(view==V_FX?V_BUS:view==V_G8?V_FX:view-1);
 }else if(shift)select_lane(d?1:-1);else if(view==V_SEQUENCE)page=(page+(d?1:7))%8;else if(view==V_SOUND||view==V_MASK||view==V_MIXER)bank^=1;else if(view==V_GLOBAL)global=(global+(d?1:5))%6;else if(view==AC_VIEW_VIS)visual=(visual+(d?1:2))%3;else if(view==V_PATCH)preset=(preset+(d?1:FP_COUNT-1))%FP_COUNT;}
 if(view!=V_SEQUENCE){editpad=16;release_off=0;}
}
void af_pad(unsigned p,int down){if(p>=16)return;unsigned bit=1u<<p,old=pads&bit;if(down)pads|=bit;else{pads&=~bit;if(editpad==p){if(release_off&&view==V_SEQUENCE){unsigned s=page*16+p;steps[lane][s]=0;lock_clear_step(s,lane);}editpad=16;release_off=0;}}if(!down||old)return;if(!shift&&af_patch_pad(&view,p))return;
 if(shift){shift_used=1;if(p==0)view=V_LANES;else if(p==1)view=V_SEQUENCE;else if(p==2){view=V_SOUND;bank=0;}else if(p==3){view=V_MIXER;bank=lane>=SD_SYNTH;}else if(p==5){view=V_MASK;bank=0;}else if(p==15)view=AC_VIEW_VIS;return;}
 if(view==V_HOME){if(p==0){view=V_SOUND;bank=0;}else if(p==1)view=V_PADS;else if(p==2)view=V_LANES;else if(p==6){view=V_MIXER;bank=lane>=SD_SYNTH;}else if(p==7)view=V_SEQUENCE;else if(p==8){view=V_PATCH;preset=loaded;af_patch_select(loaded);}else if(p==9){view=V_GLOBAL;global=0;}else if(p==10){view=V_MASK;bank=0;}else if(p==12)view=V_FX;else if(p==15)view=AC_VIEW_VIS;}
 else if(view==V_PATCH){if(!p)view=V_CONFIRM;else if(p==1)view=V_HOME;}
 else if(view==V_G8){g8_sel=(g8_sel&48)+p;g8[4+g8_sel]=g8[4+g8_sel]?0:15;dirty=1;}
 else if(view==V_CONFIRM){if(!p)load();if(p<2)view=V_PATCH;}
 /* A step turns on when pressed; an active step turns off on release, unless
  * it was edited (locks, velocity, REC) while held. */
 else if(view==V_SEQUENCE){unsigned s=page*16+p;release_off=steps[lane][s]!=0;if(!release_off)steps[lane][s]=100;editpad=p;}
 else if(view==V_SOUND||view==V_LANES){if(p<SD_LANES){lane=p;hit(p,100);}}
 else if(view==V_PADS){if(p<SD_LANES)hit(p,100);}
 else if(view==V_MIXER){if(p<SD_LANES){unsigned q=SD_P(p,SK_ON);fe_set(&engine,q,engine.param[q]?0:1);dirty=1;}}
}
void af_encoder(unsigned k,int d){if(af_patch_encoder(view,k,d))return;if(k>=8||!d)return;if(shift)shift_used=1;
 if(view==V_MASK){unsigned p=param_index(k);if(p<FE_COUNT){unsigned kind=p%SD_KINDS;if(d>0)mask|=1u<<kind;else mask&=~(1u<<kind);dirty=1;}}
 else if(view==V_SOUND){unsigned p=param_index(k);change(p,d);if(p<FE_COUNT&&p/SD_KINDS>=SD_SYNTH&&p%SD_KINDS==SK_V4)hit(lane,100);}
 else if(view==V_MIXER){if(k<7)change(SD_P(bank*SD_SYNTH+k,SK_LEVEL),d);else{int v=vf_fx_get(VF_LEVEL)+d;vf_fx_set(VF_LEVEL,v<0?0:v>127?127:v);dirty=1;}}
 else if(view==V_G8)g8_edit(k,d);
 else if(view==V_GRAIN||view==V_BUS)gr_edit((view==V_BUS?8:0)+k,d);
 else if(view==V_FX&&k<7){int lo=k==VF_PAN?-64:0,hi=k==VF_PAN?63:127,v=vf_fx_get(k)+d;vf_fx_set(k,v<lo?lo:v>hi?hi:v);dirty=1;}
 else if(view==V_SEQUENCE&&editpad<16){unsigned s=page*16+editpad;release_off=0;if(!steps[lane][s])steps[lane][s]=100;if(k==7){int v=steps[lane][s]+d*(shift?1:4);steps[lane][s]=(uint8_t)(v<1?1:v>127?127:v);}else change_lock(s,k,d);}
 else if(view==V_PATCH&&!k)preset=(preset+FP_COUNT+(d>0?1:FP_COUNT-1))%FP_COUNT;
 else if(view==V_GLOBAL){if(global==2&&!k)vf_kit_load((kit+SB_KITS+(d>0?1:SB_KITS-1))%SB_KITS);if(global==2&&k==1&&engine.vintage!=(unsigned)(d>0)){engine.vintage=d>0;dirty=1;}if(global==0&&k==3){g8[1]=d>0;dirty=1;}
 if(global==0&&k==2){
  static const unsigned options[]={8,12,16,24};
  int i=0;while(i<3&&options[i]!=budget)i++;
  budget=options[d<=-i?0:d>=3-i?3:i+d];
 }
 if(global==0&&!k){int v=(int)master+d;master=v<0?0:v>127?127:(unsigned)v;}if(global==1&&!k){int v=(int)tempo+d;tempo=v<30?30:v>300?300:(unsigned)v;}if(global==3){if(!k){int c=(int)midi_channel+d;midi_channel=c<0?0:c>15?15:(unsigned)c;}else if(k==1&&d){midi_clock=d>0;clock_wait=clock_acc=clock_ticks=0;}else if(k==2&&d)midi_transport=d>0;}}
}
void af_fader(unsigned f,unsigned v){if(f>=4)return;if(v>127)v=127;if(view==V_MIXER&&!f){vf_fx_set(VF_LEVEL,v);dirty=1;}}
void af_wheel(unsigned w,int v){(void)w;(void)v;}
static void step_hits(void){uint8_t v[SD_LANES];unsigned any=0;for(unsigned l=0;l<SD_LANES;l++){v[l]=0;unsigned s=steps[l][position];if(!s||!engine.param[SD_P(l,SK_ON)])continue;if((rand32()%10000)<(unsigned)(engine.param[SD_P(l,SK_PROB)]*10000+.5f)){v[l]=(uint8_t)s;any=1;}}if(any){static float values[SD_LANES][SD_KINDS];unsigned masks[SD_LANES]={0};for(unsigned i=0;i<lock_count;i++)if(lock_step[i]==position){unsigned l=lock_key[i]>>4,k=lock_key[i]&15u;if(v[l]){values[l][k]=lock_decode(SD_P(l,k),lock_value[i]);masks[l]|=1u<<k;}}for(unsigned l=0;l<SD_LANES;l++)if(v[l])fe_lock(&engine,l,masks[l],values[l]);fe_hits(&engine,v);for(unsigned l=0;l<SD_LANES;l++)if(v[l])flash|=1u<<l;flash_at=clock_ms;}}
void af_render_q15(int32_t*out,unsigned frames){while(frames){unsigned n=frames>32?32:frames,step=FE_RATE*15/tempo;engine.tempo=(float)tempo;
 if(playing&&!clock_wait){if(!elapsed)step_hits();unsigned left=step-elapsed;if(!midi_clock&&n>left)n=left;}
 fe_render(&engine,out,n);
 if(gr[GR_ON])gr_process(out,n);
 if(!g8[1])g8_process(out,n,step);
 vf_fx_process(out,n,tempo);
 if(g8[1])g8_process(out,n,step);
 for(unsigned i=0;i<n*2;i++)out[i]=out[i]*(int32_t)master/127;
 af_visual_capture(out,n);
 clock_now+=n;if(playing){elapsed+=n;if(midi_clock){if(elapsed>step*8)elapsed=step*8;}else if(elapsed>=step){elapsed-=step;position=(position+1)%SD_STEPS;}}out+=n*2;frames-=n;}}
void af_render(unsigned n){if(n>256)n=256;int32_t q[64];for(unsigned at=0;at<n;){unsigned m=n-at>32?32:n-at;af_render_q15(q,m);for(unsigned i=0;i<m*2;i++)output[at*2+i]=q[i]/32768.f;at+=m;}}
float*af_output(void){return output;}unsigned af_voice_count(void){return fe_count(&engine);}
unsigned af_control_get(unsigned i){return i==0?view:i==1?bank:i==2?page:i==3?shift:i==4?playing:i==5?position:i==6?global:i==7?lane:0;}
const int16_t*af_visual_data(void){return tlbx_visual_data();}const uint16_t*af_visual_bins(void){return tlbx_visual_bins();}
void af_hardware_metrics(unsigned c,unsigned l){metrics[0]=c;metrics[1]=l;hw=1;}void af_hardware_profile(unsigned r,unsigned i,unsigned o){profile[0]=r;profile[1]=i;profile[2]=o;}void af_hardware_worker(unsigned a,unsigned b,unsigned c){worker[0]=a;worker[1]=b;worker[2]=c;}void af_hardware_overload(const uint32_t*v){for(unsigned i=0;i<8;i++)overload[i]=v[i];}
/* Pads: the selected lane's steps in the sequencer; lane lights elsewhere. */
unsigned af_pad_lights(unsigned ms){unsigned patchlights;if(af_patch_lights(view,ms,&patchlights))return patchlights;clock_ms=ms;if(ms-flash_at>90u)flash=0;unsigned b=0;
 if(view==V_G8){for(unsigned j=0;j<16;j++)if(g8[4+(g8_sel&48)+j])b|=1u<<j;return b;}
 if(view==V_SEQUENCE){for(unsigned i=0;i<16;i++)if(steps[lane][page*16+i])b|=1u<<i;return b;}
 if(view==V_SOUND||view==V_LANES)return (1u<<lane)|flash;
 if(view==V_PADS)return flash;
 if(view==V_MIXER){for(unsigned l=0;l<SD_LANES;l++)if(engine.param[SD_P(l,SK_ON)])b|=1u<<l;return b;}
 for(unsigned i=0;i<16;i++){if(steps[lane][page*16+i])b|=1u<<i;}return b;}
unsigned af_button_lights(void){return(playing?1u<<16:0)|(shift?1u<<11:0);}
float vf_get(unsigned p){return p<FE_COUNT?engine.param[p]:0;}int vf_set(unsigned p,float v){int ok=fe_set(&engine,p,v);if(ok)dirty=1;return ok;}
unsigned vf_step(unsigned s){return s<SD_LANES*SD_STEPS?steps[s/SD_STEPS][s%SD_STEPS]:0;}int vf_set_step(unsigned s,unsigned v){if(s>=SD_LANES*SD_STEPS||v>127)return 0;steps[s/SD_STEPS][s%SD_STEPS]=(uint8_t)v;if(!v)lock_clear_step(s%SD_STEPS,s/SD_STEPS);return 1;}
/* Simulator project access to step locks: packed step<<16 | lane<<12 | kind<<8 | raw value. */
unsigned vf_lock_count(void){return lock_count;}
unsigned vf_lock(unsigned i){return i<lock_count?(unsigned)lock_step[i]<<16|(unsigned)lock_key[i]<<8|lock_value[i]:0xffffffffu;}
int vf_set_lock(unsigned s,unsigned l,unsigned k,unsigned raw){return lock_set(s,l,k,raw);}
void vf_clear_locks(void){lock_clear_all();}
/* Settings: 0 tempo, 1 reserved (0), 2 randomization mask, 3 vintage sample playback
 * (0/1), 4 reserved (0), 5 master. */
unsigned vf_setting(unsigned s){if(s==7)return budget;if(s>=8&&s<76)return g8[s-8];if(s>=76&&s<90)return gr[s-76];return s==0?tempo:s==2?mask:s==3?engine.vintage:s==5?master:0;}
float vf_meta(unsigned p,unsigned f){if(p>=FE_COUNT)return 0;return f==0?me_params[p].lo:f==1?me_params[p].hi:f==2?(float)me_params[p].discrete:me_params[p].initial;}
const char*vf_label(unsigned p){return p<FE_COUNT?me_params[p].label:"";}
unsigned vf_knob(unsigned k){return param_index(k);}
int vf_set_setting(unsigned s,unsigned v){
 if(s==7&&(v==8||v==12||v==16||v==24)){budget=v;return 1;}
 if(s>=8&&device_valid(s-8,v)){
  if(s<76)g8[s-8]=v;else {gr[s-76]=v;if(s==76&&!v)gr_reset();}
  return 1;
 }
 if(!s&&v>=30&&v<=300){tempo=v;return 1;}if(s==2&&v<(1u<<SD_KINDS)){mask=v;return 1;}if(s==3&&v<=1){engine.vintage=v;return 1;}if((s==1||s==4)&&!v)return 1;if(s==5&&v<=127){master=v;return 1;}return 0;}
static void row(unsigned r,const char*label,float v,float lo,float hi){char text[24];ui_fixed(text,v,v==(float)(int)v?0:2);ui_row(r,label,text,v,lo,hi);}
static void value_row(unsigned k,unsigned p,float value,unsigned locked){
 static const char*filters[4]={"MOOG LP","LOWPASS","HIGHPASS","BANDPASS"};
 unsigned kind=p%SD_KINDS,l=p/SD_KINDS;const char*label=sd_kind_label(l,kind),*t=0;unsigned n=(unsigned)value;char text[8],marked[16];
 if(locked){unsigned i=0;for(;label[i]&&i<12;i++)marked[i]=label[i];marked[i++]=' ';marked[i++]='*';marked[i]=0;label=marked;}
 if(kind==SK_V4&&l>=SD_SYNTH)t=sb_label(n);else if(kind==SK_FTYPE)t=filters[n];else if(kind==SK_ON)t=n?"ON":"OFF";else if(kind==SK_PRE)t=n?"PRE":"POST";else if((kind==SK_GROUP||kind==SK_CUTBY)&&!n)t="NONE";
 else if(!me_params[p].discrete){ui_format(text,(int)(value*100+.5f));ui_row(k,label,text,value,0,1);return;}
 if(t)ui_row(k,label,t,value,me_params[p].lo,me_params[p].hi);else row(k,label,value,me_params[p].lo,me_params[p].hi);
}
static void parameter_row(unsigned k,unsigned p){value_row(k,p,engine.param[p],0);}
static void lane_grid(unsigned y){for(unsigned l=0;l<SD_LANES;l++){unsigned x=8+l%7*32,yy=y+l/7*22;ui_rect(x,yy,28,18,l==lane?UI_ORANGE:(flash&(1u<<l))?UI_PURPLE:UI_SLATE);char t[3];ui_format(t,(int)l+1);ui_text(x+4,yy+3,24,UI_INK,t);}}
void af_draw(void){if(af_patch_draw(view,playing))return;
 const char*title=view==V_HOME?"SYNDRM":view==V_SOUND||view==V_SEQUENCE||view==V_MASK?sd_lane_names[lane]:view==V_G8?"G8":view==V_GRAIN?"GRANULATOR":view==V_BUS?"GRAIN BUS":view==V_FX?"EFFECTS":view==V_MIXER?(bank?"MIX SAMPLES":"MIX SYNTHS"):view==V_LANES?"LANES":view==V_PADS?"DRUM PADS":view==AC_VIEW_VIS?"VISUALIZER":"GLOBAL";
 ui_begin();ui_header(title,UI_INK,view==V_SOUND||view==V_SEQUENCE||view==V_MASK?(int)lane:-1,view==V_SEQUENCE?(int)page:-1);if(dirty)ui_text(150,3,12,UI_ORANGE,"*");
 if(shift&&!shift_used){static const char*shortcuts[8]={"GLOBE: HOME","PAD 1: LANES","PAD 2: SEQ","PAD 3: SOUND","PAD 4: MIXER","PAD 6: RAND MASK","ARROWS: LANE","ARP: RANDOMIZE"};for(unsigned i=0;i<8;i++)ui_text(8,UI_ROW0+i*UI_ROWH,224,UI_ORANGE,shortcuts[i]);}
 else if(view==V_HOME){static const char*menu[8]={"P1 SOUND / P2 PADS","P3 LANES","P7 MIX / P8 SEQ","P9 PATCHES","P10 GLOBAL","P11 MASK","P13 FX","P16 VISUALIZER"};for(unsigned i=0;i<8;i++)ui_text(8,UI_ROW0+i*UI_ROWH,224,UI_INK,menu[i]);}
 else if(view==V_SOUND||view==V_MASK){for(unsigned k=0;k<8;k++){unsigned p=param_index(k);if(p>=FE_COUNT)continue;if(view==V_MASK)ui_row(k,sd_kind_label(lane,p%SD_KINDS),mask&(1u<<(p%SD_KINDS))?"ON":"OFF",0,0,0);else parameter_row(k,p);}
  ui_text(8,UI_LEGEND,224,UI_PURPLE,view==V_MASK?"SHIFT ARP: APPLY TO LANE":bank?"FILTER / CHOKE":"VOICE / MIX");ui_text(8,UI_LEGEND2,224,UI_ORANGE,lane>=SD_SYNTH&&!engine.sample[lane-SD_SYNTH].frames?"NO SAMPLE LOADED":"PADS 1-14: LANE");}
 else if(view==V_MIXER){for(unsigned k=0;k<7;k++){unsigned l=bank*SD_SYNTH+k;char text[8];ui_format(text,(int)(engine.param[SD_P(l,SK_LEVEL)]*100+.5f));ui_row(k,sd_lane_names[l],engine.param[SD_P(l,SK_ON)]?text:"OFF",engine.param[SD_P(l,SK_LEVEL)],0,1);}row(7,"TRACK LEVEL",(float)vf_fx_get(VF_LEVEL),0,127);ui_text(8,UI_LEGEND2,224,UI_PURPLE,"PADS: SEQ ON/OFF");}
 else if(view==V_G8){
  ui_row(0,"G8",g8[0]?"ON":"OFF",0,0,0);
  row(1,"RATE X",1u<<g8[2],1,16);row(2,"SMOOTH MS",g8[3],0,100);
  row(3,"STEP",g8_sel+1,1,64);row(4,"GAIN",g8[4+g8_sel],0,15);
  ui_text(8,124,220,UI_MUTED,g8[1]?"POST FX":"PRE FX");
  for(unsigned j=0;j<16;j++){
   unsigned s=(g8_sel&48)+j,h=1+2*g8[4+s];
   ui_rect(8+j*14,176-h,11,h,s==g8_sel?UI_ORANGE:UI_INK);
   if(g8[0]&&s==g8_head)ui_rect(8+j*14,178,11,3,UI_ORANGE);
  }
  ui_dots(166,UI_LEGEND,4,g8_sel/16);
  ui_text(8,UI_LEGEND,148,UI_MUTED,"K6: PAGE");
 }else if(view==V_GRAIN||view==V_BUS){
  for(unsigned k=0;k<8;k++){
   unsigned i=k+(view==V_BUS?8:0);
   if(i>=GR_COUNT)break;
   int scale=i==GR_SIZE?2:1,offset=i==GR_PITCH?36:0;
   if(gr_max[i]==1)ui_row(k,gr_label[i],gr[i]?"ON":"OFF",0,0,0);
   else row(k,gr_label[i],gr[i]*scale-offset,(i==GR_SIZE?8:i==GR_RATE?1:0)-offset,gr_max[i]*scale-offset);
  }
 }else if(view==V_FX){for(unsigned k=0;k<7;k++)row(k,fxnames[k],(float)vf_fx_get(k),k==VF_PAN?-64:0,k==VF_PAN?63:127);}
 else if(view==V_SEQUENCE&&editpad<16){unsigned s=page*16+editpad;for(unsigned k=0;k<7;k++){unsigned kind=lock_kind(k);if(kind<SD_KINDS)value_row(k,SD_P(lane,kind),lock_or_knob(s,lane,kind),lock_find(s,lane,kind)>=0);}row(7,"VELOCITY",(float)steps[lane][s],0,127);
  char text[24]="STEP ";ui_format(text+5,(int)s+1);ui_text(8,UI_LEGEND,224,UI_PURPLE,bank?"FILTER L/R: BANK":"VOICE  L/R: BANK");ui_text(8,UI_LEGEND2,100,UI_ORANGE,text);ui_text(110,UI_LEGEND2,122,UI_ORANGE,"REC: CLEAR");}
 else if(view==V_SEQUENCE){row(0,"STEP",(float)(page*16)+1,1,128);row(1,"LOCKS USED",(float)lock_count,0,SD_LOCKS);ui_text(8,76,224,UI_MUTED,"HOLD STEP + KNOB:");ui_text(8,94,224,UI_MUTED,"K1-K7 LOCK");ui_text(8,112,224,UI_MUTED,"K8 VELOCITY");ui_text(8,130,224,UI_MUTED,"SHIFT+ARROWS: LANE");for(unsigned k=0;k<16;k++){unsigned s=page*16+k;ui_rect(8+k%8*28,150+k/8*20,23,14,position==s&&playing?UI_ORANGE:steps[lane][s]?(step_locked(lane,s)?UI_INK:UI_PURPLE):UI_SLATE);}}
 else if(view==V_LANES||view==V_PADS){ui_text(8,UI_ROW0,224,UI_INK,view==V_PADS?"PADS 1-14 PLAY LANES":"PADS 1-14 SELECT LANE");ui_text(8,UI_ROW0+UI_ROWH,224,UI_ORANGE,sd_lane_names[lane]);lane_grid(90);ui_text(8,150,224,UI_MUTED,"1-7 SYNTH  8-14 SAMPLE");}
 else if(view==AC_VIEW_VIS){af_visual_prepare(visual);ui_plot(visual,8,40,224,164,UI_PURPLE);}
 else if(view==V_GLOBAL){if(global==0){row(0,"MASTER",master,0,127);row(1,"ACTIVE LANES",af_voice_count(),0,14);row(2,"GRAIN BUDGET",budget,8,24);ui_row(3,"G8 POSITION",g8[1]?"POST FX":"PRE FX",0,0,0);row(4,"AUDIO %",hw?metrics[0]:0,0,100);row(5,"LATE BUFFERS",hw?metrics[1]:0,0,0);ui_text(8,150,224,UI_MUTED,"14 LANES / 44.1K / 16BIT");}
  else if(global==1){row(0,"TEMPO",tempo,30,300);row(1,"LENGTH",128,0,0);for(unsigned i=0;i<3;i++)row(2+i,i==0?"RENDER US":i==1?"IRQ US":"OTHER US",profile[i],0,0);}
  else if(global==2){char n[16];ui_format(n,(int)kit+1);{unsigned i=0;while(n[i])i++;n[i++]=' ';const char*m=sb_kit_name(kit);for(unsigned j=0;m[j]&&i<15;j++)n[i++]=m[j];n[i]=0;}ui_row(0,"KIT",n,(float)kit,0,SB_KITS-1);ui_row(1,"PLAYBACK",engine.vintage?"VINTAGE":"SMOOTH",0,0,0);row(2,"LANES LOADED",(float)fe_samples_loaded(&engine),0,7);row(3,"BANK SOUNDS",(float)SB_COUNT,0,0);row(4,"BANK KB",(float)(SB_BYTES/1024u),0,0);ui_text(8,130,224,UI_MUTED,"K1 KIT K2 PLAYBACK");ui_text(8,148,224,UI_MUTED,"PARA K5: SOUND");}
  else if(global==3){row(0,"MIDI CHANNEL",(float)(midi_channel+1),1,16);ui_row(1,"MIDI CLOCK",midi_clock?"MIDI IN":"INT",0,0,0);ui_row(2,"TRANSPORT",midi_transport?"ON":"OFF",0,0,0);}
  else if(global==4){static const char*about[11]={"TLBX-1 SYNDRM","VERSION " TLBX_VERSION,"BUILD 8","ID SMK-37_986","BY MMI STUDIOS","RICHARD BAKOS","BASED ON MELODEE","LEO KUROSHITA","SMK: CHANCETHEMAKER","LICENSE GPL-3.0","TLBX.MMISTUDIOS.IO"};for(unsigned k=0;k<11;k++)ui_text(8,UI_ROW0+k*14,228,k==0?UI_ORANGE:k<4?UI_INK:UI_MUTED,about[k]);}
  else{static const char*n[8]={"TOTAL US","RENDER US","SCAN US","USB US","OTHER US","VOICES BEFORE","LIMIT US","SCAN IRQS"};for(unsigned i=0;i<8;i++)row(i,n[i],overload[i],0,0);}ui_dots(166,UI_LEGEND,6,global);}
 ui_rect(0,UI_FOOT-5,240,1,UI_SLATE);ui_text(8,UI_FOOT,224,UI_MUTED,shift?"SHIFT: P1 LANES / ARP RAND":playing?"PLAY":"STOP");
}

#if defined(__wasm__)
/* Simulator access to the factory presets (browser preset menu). Loading behaves
 * as on the device: it replaces the sound (and a preset's sequence, if it has one). */
unsigned vf_preset_count(void){return FP_COUNT;}
const char *vf_preset_name(unsigned i){return i<FP_COUNT?fp_names[i]:"";}
int vf_preset_load(unsigned i){if(i>=FP_COUNT)return 0;preset=i;load();return 1;}
unsigned vf_preset_loaded(void){return loaded;}
#endif

int af_patch_factory_load(unsigned i){if(i>=FP_COUNT)return 0;preset=i;load();return 1;}
const char *af_patch_factory_name(unsigned i){return i<FP_COUNT?fp_names[i]:"";}
void af_patch_sound_loaded(unsigned i,int clean){loaded=i;dirty=clean?0:1;}
unsigned af_patch_sound_dirty(void){return dirty;}
unsigned af_patch_factory_sequence(unsigned i){return fp_sequence(i)!=0;}

/* SPDX-License-Identifier: GPL-3.0-only */
#include "patch.h"
#include "runtime.h"
#include "control.h"
#include "storage.h"
#define PARAMS FE_COUNT
#define ENGINE_ID 6u
/* Legacy records have 14 bytes per lane. Keep all nine continuous/sample
 * fields at their original resolution and combine five discrete fields. */
#define LEGACY (28u+PARAMS)
#define LANE_BYTES 11u
#define FX_AT (12u+SD_LANES*LANE_BYTES)
#define MASK_AT (FX_AT+8u)
#define DEV_AT (MASK_AT+4u)
#define PAYLOAD (DEV_AT+50u+4u)
static unsigned packed(unsigned i){
 if(i<4)return vf_setting(8+i);
 if(i>=36)return vf_setting(76+i-36);
 unsigned s=12+(i-4)*2;
 return vf_setting(s)|(vf_setting(s+1)<<4);
}
typedef char payload_fits[(PAYLOAD<=AF_STORE_PATCH_MAX&&PAYLOAD<=AF_PATCH_BYTES)?1:-1];
static unsigned char data[AF_PATCH_BYTES];
static unsigned selection,current,pending,request_id,slot,bytes,status,occupancy[4],confirm,save_destination;
static uint32_t read32(unsigned at){return (uint32_t)data[at]|(uint32_t)data[at+1]<<8|(uint32_t)data[at+2]<<16|(uint32_t)data[at+3]<<24;}
static void put32(unsigned at,uint32_t v){for(unsigned j=0;j<4;j++)data[at+j]=(unsigned char)(v>>(j*8));}
static uint32_t hash(unsigned n){uint32_t h=2166136261u;for(unsigned i=0;i<n-4;i++)h=(h^data[i])*16777619u;return h;}
static unsigned char encode(unsigned i,float v){return (unsigned char)(me_params[i].discrete?v:v*SD_QUANT+.5f);}
static void put_lane(unsigned l){
 unsigned i=SD_P(l,0);
 uint8_t *d=data+12+l*LANE_BYTES;
 for(unsigned k=0;k<=SK_PROB;k++)d[k]=encode(i+k,vf_get(i+k));
 d[7]=encode(i+SK_CUTOFF,vf_get(i+SK_CUTOFF));
 d[8]=encode(i+SK_RES,vf_get(i+SK_RES));
 d[9]=(unsigned)vf_get(i+SK_ON)|((unsigned)vf_get(i+SK_FTYPE)<<1)|((unsigned)vf_get(i+SK_PRE)<<3);
 d[10]=(unsigned)vf_get(i+SK_GROUP)|((unsigned)vf_get(i+SK_CUTBY)<<4);
}
static float decode(unsigned i,unsigned n){
 unsigned v;
 if(n==LEGACY)v=data[12+i];
 else{
  const uint8_t*d=data+12+(i/SD_KINDS)*LANE_BYTES;
  unsigned k=i%SD_KINDS;
  switch(k){
   case SK_ON:v=d[9]&1;break;
   case SK_FTYPE:v=(d[9]>>1)&3;break;
   case SK_PRE:v=d[9]>>3;break;
   case SK_GROUP:v=d[10]&15;break;
   case SK_CUTBY:v=d[10]>>4;break;
   case SK_CUTOFF:v=d[7];break;
   case SK_RES:v=d[8];break;
   default:v=d[k];break;
  }
 }
 return me_params[i].discrete?(float)v:v/SD_QUANT;
}
static int fx_value(unsigned i,unsigned at){return (int)data[at+i]-(i==5?64:0);}
static void capture(void){
 put32(0,0x31505344u);put32(4,ENGINE_ID);put32(8,PARAMS);
 for(unsigned l=0;l<SD_LANES;l++)put_lane(l);
 for(unsigned i=0;i<7;i++){data[FX_AT+i]=(unsigned char)(vf_fx_get(i)+(i==5?64:0));}data[FX_AT+7]=(unsigned char)vf_setting(3); /* vintage sample playback */
 put32(MASK_AT,vf_setting(2));
 for(unsigned i=0;i<50;i++)data[DEV_AT+i]=packed(i);
 put32(PAYLOAD-4,hash(PAYLOAD));bytes=PAYLOAD;
}
static int restore(unsigned n){
 if((n!=LEGACY&&n!=PAYLOAD)||read32(0)!=0x31505344u||read32(4)!=ENGINE_ID||read32(8)!=PARAMS||read32(n-4)!=hash(n))return 0;
 unsigned fx=n==LEGACY?12+PARAMS:FX_AT;
 for(unsigned i=0;i<PARAMS;i++){float v=decode(i,n);if(!(v>=me_params[i].lo&&v<=me_params[i].hi))return 0;}
 for(unsigned i=0;i<7;i++){int v=fx_value(i,fx);if(v<(i==5?-64:0)||v>(i==5?63:127))return 0;}
 if(read32(fx+8)>=(1u<<SD_KINDS)||data[fx+7]>1)return 0;
 if(n==PAYLOAD){
  for(unsigned i=0;i<4;i++)if(!device_valid(i,data[DEV_AT+i]))return 0;
  for(unsigned i=0;i<14;i++)if(!device_valid(68+i,data[DEV_AT+36+i]))return 0;
 }
 device_reset();
 if(n==PAYLOAD){
  for(unsigned i=0;i<4;i++)vf_set_setting(8+i,data[DEV_AT+i]);
  for(unsigned i=0;i<64;i++)vf_set_setting(12+i,(data[DEV_AT+4+i/2]>>(4*(i%2)))&15);
  for(unsigned i=0;i<14;i++)vf_set_setting(76+i,data[DEV_AT+36+i]);
 }
 for(unsigned i=0;i<PARAMS;i++)vf_set(i,decode(i,n));
 for(unsigned i=0;i<7;i++)vf_fx_set(i,fx_value(i,fx));
 vf_set_setting(2,read32(fx+8));vf_set_setting(3,data[fx+7]);
 return 1;
}
void af_patch_reset(void){selection=current=pending=slot=bytes=status=confirm=save_destination=0;request_id++;for(unsigned i=0;i<4;i++)occupancy[i]=0;}
void af_patch_origin(unsigned i){current=selection=i;status=AF_PATCH_LOADED;}
unsigned af_patch_selection(void){return selection;}unsigned af_patch_current(void){return current;}
unsigned af_patch_status(void){return status;}unsigned af_patch_dirty(void){return af_patch_sound_dirty();}
unsigned af_patch_pending(void){return pending;}unsigned af_patch_request_id(void){return request_id;}
unsigned af_patch_slot(void){return slot;}unsigned af_patch_bytes(void){return bytes;}
unsigned char *af_patch_buffer(void){return data;}
void af_patch_slots_bank(unsigned bank,unsigned mask){if(bank<4)occupancy[bank]=mask&65535u;}
void af_patch_slots(unsigned mask){af_patch_slots_bank(0,mask);}
unsigned af_patch_occupied(void){return occupancy[selection>=64?(selection-64)/16:0];}
int af_patch_select(unsigned i){if(i>=128||pending)return 0;selection=i;status=AF_PATCH_READY;return 1;}
int af_patch_load(unsigned i){
 if(i>=128||pending)return 0;
 selection=i;
 if(i<64){if(!af_patch_factory_load(i)){status=AF_PATCH_ERROR;return 0;}af_patch_origin(i);return 1;}
 slot=i-64;bytes=0;pending=AF_PATCH_LOAD;request_id++;status=AF_PATCH_BUSY;return 1;
}
int af_patch_save(unsigned s){if(s>=64||pending)return 0;slot=s;capture();pending=AF_PATCH_SAVE;request_id++;status=AF_PATCH_BUSY;return 1;}
int af_patch_complete(unsigned id,int success,unsigned n){
 if(!pending||id!=request_id)return 0;
 unsigned op=pending;pending=0;
 if(!success||(op==AF_PATCH_LOAD&&!restore(n))){status=AF_PATCH_ERROR;return 0;}
 occupancy[slot/16]|=1u<<(slot%16);current=selection=64+slot;
 status=op==AF_PATCH_SAVE?AF_PATCH_SAVED:AF_PATCH_LOADED;
 int clean=1;
 if(op==AF_PATCH_SAVE){
  for(unsigned i=0;i<PARAMS;i++)if(vf_get(i)!=decode(i,PAYLOAD))clean=0;
  for(unsigned i=0;i<7;i++)if(vf_fx_get(i)!=fx_value(i,FX_AT))clean=0;
  for(unsigned i=0;i<50;i++)if(packed(i)!=data[DEV_AT+i])clean=0;
  if(vf_setting(3)!=data[FX_AT+7]||vf_setting(2)!=read32(MASK_AT))clean=0;
 }
 af_patch_sound_loaded(current,clean);return 1;
}
static void browse(int d){int n=(int)(selection%16)+d;selection=(selection/16)*16+(unsigned)(n<0?0:n>15?15:n);status=AF_PATCH_READY;}
static void ask(unsigned*view,unsigned kind){if(pending)return;confirm=kind;*view=10;}
static void execute(unsigned*view){if(confirm==AF_PATCH_SAVE)af_patch_save(selection-64);else af_patch_load(selection);*view=9;confirm=0;}
int af_patch_button(unsigned*view,unsigned b,unsigned shift){
 /* Do not let the retired factory-only confirmation handler consume a shifted
  * PARA/Left press while a banked confirmation is open. */
 if(shift)return *view==10&&(b==AC_PARA||b==AC_LEFT);
 if(b==AC_PATCH){if(*view==9)ask(view,AF_PATCH_LOAD);else if(*view!=10){*view=9;selection=current;save_destination=0;}return 1;}
 if(*view==10&&(b==AC_PARA||b==AC_LEFT)){if(b==AC_PARA)execute(view);else{confirm=0;*view=9;}return 1;}
 if(*view==11&&(b==AC_LEFT||b==AC_PARA)){*view=9;save_destination=0;return 1;}
 if(*view==9&&(b==AC_LEFT||b==AC_RIGHT)){if(!pending)browse(b==AC_RIGHT?1:-1);return 1;}return 0;
}
int af_patch_pad(unsigned*view,unsigned p){
 if(*view==11){unsigned b=p<4?p:p>=8&&p<12?p-4:8;if(b<8&&(!save_destination||b>=4)){selection=b*16;*view=9;save_destination=0;status=AF_PATCH_READY;}return 1;}
 if(*view==10){if(p==0)execute(view);else if(p==1){confirm=0;*view=9;}return 1;}
 if(*view!=9)return 0;
 if(pending)return 1;
 if(p==0)ask(view,AF_PATCH_LOAD);else if(p==1)*view=V_HOME;
 else if(p==2){if(selection<64){save_destination=1;*view=11;}else ask(view,AF_PATCH_SAVE);}
 else if(p==3){save_destination=0;*view=11;}
 return 1;
}
int af_patch_encoder(unsigned view,unsigned k,int d){if(view!=9)return 0;if(!k&&!pending)browse(d);return 1;}
int af_patch_lights(unsigned view,unsigned ms,unsigned*out){if(view==11){unsigned b=selection/16,p=b<4?b:b+4;*out=save_destination?0x0f00u:0x0f0fu;if((ms/250)%2)*out&=~(1u<<p);return 1;}if(view==9||view==10){*out=view==9?15u:3u;return 1;}return 0;}
int af_patch_draw(unsigned view,unsigned playing){
 if(view<9||view>11)return 0;
 ui_begin();ui_header(view==11?"BANK SELECT":view==10?"CONFIRM":"PATCHES",UI_INK,-1,-1);
 if(view==11){ui_text(8,40,224,UI_INK,save_destination?"SAVE: CHOOSE USER BANK":"FACTORY: PADS 1-4");ui_text(8,64,224,UI_INK,"USER: PADS 9-12");static const char*genres[4]={"F1 ORIGINALS","F2 INDUSTRIAL","F3 AMBIENT","F4 TECHNO-TRANCE"};for(unsigned i=0;i<4;i++)ui_text(8,96+i*20,224,UI_MUTED,genres[i]);ui_text(8,186,224,UI_MUTED,"LEFT / PARA: CANCEL");}
 else {char label[40],n[12];unsigned b=selection/16;label[0]=b<4?'F':'U';label[1]=(char)('1'+b%4);label[2]=' ';label[3]='#';label[4]=(char)('0'+(selection%16+1)/10);label[5]=(char)('0'+(selection%16+1)%10);label[6]=0;
 ui_text(8,34,224,UI_ORANGE,label);ui_text(8,62,224,UI_INK,selection<64?af_patch_factory_name(selection):(occupancy[(selection-64)/16]&(1u<<(selection%16)))?"USER PATCH":"EMPTY USER PATCH");(void)n;
 ui_text(8,100,224,UI_MUTED,view==10?(confirm==AF_PATCH_SAVE?"SAVE / REPLACE USER PATCH?":selection<64&&af_patch_factory_sequence(selection)?"REPLACE SOUND + SEQUENCE?":"REPLACE CURRENT SOUND?"):"ARROWS / K1: PATCH");
 ui_text(8,130,224,UI_INK,view==10?"P1 CONFIRM / P2 CANCEL":"P1 LOAD / P2 HOME");
 if(view!=10)ui_text(8,156,224,UI_INK,"P3 SAVE / P4 BANKS");
 ui_text(8,185,224,status==AF_PATCH_ERROR?UI_ORANGE:UI_MUTED,status==AF_PATCH_BUSY?"STORAGE BUSY":status==AF_PATCH_ERROR?"STORAGE FAILED / EMPTY":status==AF_PATCH_SAVED?"SAVED":status==AF_PATCH_LOADED?"LOADED":"");
 }ui_text(8,UI_FOOT,224,playing?UI_ORANGE:UI_MUTED,playing?"PLAY":"STOP");return 1;
}


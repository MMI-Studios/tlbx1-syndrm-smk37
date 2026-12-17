/* SPDX-License-Identifier: GPL-3.0-only
 * Original TLBX pixel font and hardware-independent projection. No runtime
 * coupling; unavailable host values remain visibly unavailable. */
#include "display.h"
static const uint8_t display_font[96][5]={
 ['!'-32]={0,0,95,0,0},['?'-32]={2,1,81,9,6},
 ['A'-32]={126,9,9,9,126},['B'-32]={127,73,73,73,54},
 ['C'-32]={62,65,65,65,34},['D'-32]={127,65,65,34,28},
 ['E'-32]={127,73,73,73,65},['F'-32]={127,9,9,9,1},
 ['G'-32]={62,65,73,73,58},['H'-32]={127,8,8,8,127},
 ['I'-32]={0,65,127,65,0},['J'-32]={32,64,65,63,1},
 ['K'-32]={127,8,20,34,65},['L'-32]={127,64,64,64,64},
 ['M'-32]={127,2,12,2,127},['N'-32]={127,2,4,8,127},
 ['O'-32]={62,65,65,65,62},['P'-32]={127,9,9,9,6},
 ['Q'-32]={62,65,81,33,94},['R'-32]={127,9,25,41,70},
 ['S'-32]={38,73,73,73,50},['T'-32]={1,1,127,1,1},
 ['U'-32]={63,64,64,64,63},['V'-32]={31,32,64,32,31},
 ['W'-32]={127,32,24,32,127},['X'-32]={99,20,8,20,99},
 ['Y'-32]={3,4,120,4,3},['Z'-32]={97,81,73,69,67},
 ['0'-32]={62,81,73,69,62},['1'-32]={0,66,127,64,0},
 ['2'-32]={98,81,73,73,70},['3'-32]={34,65,73,73,54},
 ['4'-32]={24,20,18,127,16},['5'-32]={39,69,69,69,57},
 ['6'-32]={62,73,73,73,50},['7'-32]={1,113,9,5,3},
 ['8'-32]={54,73,73,73,54},['9'-32]={38,73,73,73,62},
 ['-'-32]={8,8,8,8,8},['+'-32]={8,8,62,8,8},
 ['.'-32]={0,96,96,0,0},[':'-32]={0,54,54,0,0},
 ['/'-32]={64,32,8,2,1},['='-32]={20,20,20,20,20},
 ['%'-32]={99,19,8,100,99},['*'-32]={20,8,62,8,20},
 [','-32]={0,80,48,0,0},['<'-32]={8,20,34,65,0},['>'-32]={0,65,34,20,8},
 ['('-32]={0,28,34,65,0},[')'-32]={0,65,34,28,0},['_'-32]={64,64,64,64,64},
 ['#'-32]={20,127,20,127,20}
};

static ac_draw_command commands[64];static unsigned used;
const ac_draw_command *ac_display_data(void){return commands;}
unsigned ac_display_count(void){return used;}
unsigned ac_display_stride(void){return sizeof(ac_draw_command);}
const uint8_t *ac_display_font(void){return &display_font[0][0];}
void vd_begin(void){used=0;}
void vd_rect(unsigned x,unsigned y,unsigned w,unsigned h,unsigned color){if(used==64)return;ac_draw_command*c=&commands[used++];*c=(ac_draw_command){0,x,y,w,h,color,{0}};}
void vd_text(unsigned x,unsigned y,const char*s,unsigned color){if(used==64)return;ac_draw_command*c=&commands[used++];*c=(ac_draw_command){1,x,y,0,16,color,{0}};unsigned i=0;for(;i<19&&s[i];i++)c->text[i]=s[i];c->w=i*12;}
void vd_number(unsigned x,unsigned y,int n,unsigned color){char s[16],r[12];unsigned k=0,j=0,v=n<0?(unsigned)-n:(unsigned)n;if(n<0)s[j++]='-';do{r[k++]=(char)('0'+v%10);v/=10;}while(v&&k<11);while(k)s[j++]=r[--k];s[j]=0;vd_text(x,y,s,color);}

/* Animate-style layout helpers. Geometry, palette and conventions follow the
 * Animate firmware's display.c so every SMK instrument reads the same. */
void ui_begin(void){used=0;ui_rect(0,0,240,240,UI_BG);}
void ui_rect(unsigned x,unsigned y,unsigned w,unsigned h,unsigned color){if(used>=64||x>=240||y>=240||!w||!h)return;ac_draw_command*c=&commands[used++];*c=(ac_draw_command){0,x,y,w>240-x?240-x:w,h>240-y?240-y:h,color,{0}};}
void ui_text(unsigned x,unsigned y,unsigned w,unsigned color,const char*s){if(used>=64||x>=240||y>226)return;ac_draw_command*c=&commands[used++];*c=(ac_draw_command){1,x,y,w>240-x?240-x:w,14,color,{0}};unsigned i=0;while(s&&*s&&i<31&&i<c->w/12){unsigned ch=(unsigned char)*s++;if(ch>='a'&&ch<='z')ch-=32;c->text[i++]=(char)(ch<32||ch>127?'?':ch);}c->text[i]=0;}
static unsigned ui_len(const char*s,unsigned max){unsigned n=0;while(s&&s[n]&&n<max)n++;return n;}
void ui_text_right(unsigned xr,unsigned y,unsigned max,unsigned color,const char*s){unsigned n=ui_len(s,max/12<31?max/12:31);if(!n)return;ui_text(xr-n*12,y,n*12,color,s);}
void ui_format(char*text,int n){char reverse[12];unsigned k=0,j=0,v=n<0?(unsigned)(-(n+1))+1:(unsigned)n;if(n<0)text[k++]='-';do{reverse[j++]=(char)('0'+v%10);v/=10;}while(v);while(j)text[k++]=reverse[--j];text[k]=0;}
/* Fixed-point text without printf: decimals 0..3, rounded half away from 0. */
void ui_fixed(char*text,float v,unsigned decimals){unsigned scale=decimals>=3?1000:decimals==2?100:decimals==1?10:1;int neg=v<0;float a=neg?-v:v;unsigned long q=(unsigned long)(a*scale+.5f);char digits[16];ui_format(digits,(int)(q/scale));unsigned k=0;if(neg&&q)text[k++]='-';for(unsigned i=0;digits[i];i++)text[k++]=digits[i];if(decimals){text[k++]='.';unsigned long f=q%scale;for(unsigned d=scale/10;d;d/=10){text[k++]=(char)('0'+f/d%10);}}text[k]=0;}
void ui_number(unsigned x,unsigned y,unsigned w,unsigned color,int n){char text[16];ui_format(text,n);ui_text(x,y,w,color,text);}
/* View on the left; optional sequencer lane (orange) and step page on the right. */
void ui_header(const char*title,unsigned title_color,int lane,int page){
 ui_rect(0,0,4,20,UI_ORANGE);ui_text(10,3,140,title_color,title);
 if(lane>=0){char text[4]={'L',0,0,0},digits[4];ui_format(digits,lane+1);text[1]=digits[0];text[2]=digits[1];ui_text(170,3,36,UI_ORANGE,text);}
 if(page>=0){char text[3]={'P',(char)('1'+page%8),0};ui_text(212,3,24,UI_MUTED,text);}
 ui_rect(0,20,240,1,UI_PURPLE);ui_rect(0,21,240,1,UI_DEEP);
}
/* Label left, value right, thin position bar underneath (bipolar ranges fill
 * from the centre). A row without a range (hi<=lo) draws no bar. */
void ui_row(unsigned row,const char*label,const char*value,float v,float lo,float hi){
 unsigned y=UI_ROW0+row*UI_ROWH,vn=ui_len(value,10);unsigned room=224-vn*12;if(room>12)room-=12;
 ui_text(8,y,room,UI_MUTED,label);ui_text_right(232,y,vn*12>72?vn*12:72,UI_INK,value);
 if(!(hi>lo)||!(v==v))return;
 float t=(v-lo)/(hi-lo);
 if(t<0)t=0;
 if(t>1)t=1;
 const unsigned x=8,w=224;ui_rect(x,y+15,w,2,UI_SLATE);
 if(lo<0&&hi>0){float z=(0-lo)/(hi-lo);unsigned a=x+(unsigned)(z*w+.5f),b=x+(unsigned)(t*w+.5f);if(b>a)ui_rect(a,y+15,b-a,2,UI_PURPLE);else if(a>b)ui_rect(b,y+15,a-b,2,UI_PURPLE);ui_rect(a,y+14,1,4,UI_MUTED);}
 else{unsigned f=(unsigned)(t*w+.5f);if(f)ui_rect(x,y+15,f,2,UI_PURPLE);}
}
void ui_dots(unsigned x,unsigned y,unsigned count,unsigned current){for(unsigned k=0;k<count;k++)ui_rect(x+k*12,y+4,8,6,k==current?UI_ORANGE:UI_SLATE);}
void ui_plot(unsigned mode,unsigned x,unsigned y,unsigned w,unsigned h,unsigned color){if(used>=64)return;ac_draw_command*c=&commands[used++];*c=(ac_draw_command){2,x,y,w,h,color,{0}};c->text[0]=(char)mode;}
void ui_rule(unsigned y){ui_rect(8,y,224,1,UI_SLATE);}

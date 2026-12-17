/* SPDX-License-Identifier: GPL-3.0-only
 * SynDRM parameter table and labels. Kept out of engine.c on purpose: the linker
 * places engine.o's code and constants in the 48 KiB DSPHOT SRAM region used by
 * the audio path, and these tables are only read at control rate. */
#include "engine.h"
#define P(n,l,h,v,d) {n,l,h,v,d}
#define TAIL(n,level,ft,cut,res) P(n " LEVEL",0,1,level,0),P(n " PROB",0,1,1,0),P(n " SEQ ON",0,1,1,1),P(n " FILTER",0,3,ft,1),P(n " CUTOFF",0,1,cut,0),P(n " RES",0,1,res,0),P(n " PRE",0,1,1,1),P(n " GROUP",0,14,0,1),P(n " CUT BY",0,14,0,1)
#define NONE P("",0,0,0,1)
#define FOUR(n,a,da,b,db,c,dc,d,dd) P(n " " a,0,1,da,0),P(n " " b,0,1,db,0),P(n " " c,0,1,dc,0),P(n " " d,0,1,dd,0),NONE
#define SAMPLE(n) P(n " PITCH",0,1,.5f,0),P(n " ATTACK",0,1,0,0),P(n " DECAY",0,1,1,0),P(n " DRIVE",0,1,0,0),P(n " SAMPLE",0,SB_COUNT,0,1),TAIL(n,.8f,0,1,.2f)
const me_param me_params[FE_COUNT]={
 P("KICK PITCH",0,1,.5f,0),P("KICK DECAY",0,1,.5f,0),P("KICK ATTACK",0,1,0,0),P("KICK P ENV",0,1,0,0),P("KICK DRIVE",0,1,0,0),TAIL("KICK",1,0,.6f,.2f),
 P("SNARE TONE",0,1,.5f,0),P("SNARE DECAY",0,1,.4f,0),P("SNARE SNAPPY",0,1,.6f,0),P("SNARE ATTACK",0,1,0,0),P("SNARE DRIVE",0,1,0,0),TAIL("SNARE",.8f,0,.6f,.2f),
 FOUR("CLAP","PITCH",.5f,"DECAY",.25f,"TONE",.5f,"DRIVE",0),TAIL("CLAP",.8f,0,.6f,.2f),
 FOUR("HAT","PITCH",.664f,"DECAY",.048f,"TONE",.5f,"DRIVE",0),TAIL("HAT",1,1,1,.667f),
 FOUR("PERC1","PITCH",.5f,"DECAY",.5f,"TONE",.5f,"DRIVE",0),TAIL("PERC1",.8f,1,.7f,.2f),
 FOUR("PERC2","PITCH",.5f,"DECAY",.25f,"TONE",.65f,"DRIVE",0),TAIL("PERC2",.8f,0,.6f,.2f),
 FOUR("CRASH","PITCH",.7f,"DECAY",.7f,"TONE",.5f,"DRIVE",0),TAIL("CRASH",.8f,1,1,.5f),
 SAMPLE("SMP1"),SAMPLE("SMP2"),SAMPLE("SMP3"),SAMPLE("SMP4"),SAMPLE("SMP5"),SAMPLE("SMP6"),SAMPLE("SMP7")};
const char *const sd_lane_names[SD_LANES]={"KICK","SNARE","CLAP","HAT","PERC 1","PERC 2","CRASH","SAMPLE 1","SAMPLE 2","SAMPLE 3","SAMPLE 4","SAMPLE 5","SAMPLE 6","SAMPLE 7"};
static const char *const tail_labels[9]={"LEVEL","PROB","SEQ ON","FILTER","CUTOFF","RES","PRE DRIVE","CUT GROUP","CUT BY"};
static const char *const voice_labels[8][5]={{"PITCH","DECAY","ATTACK","PITCH ENV","DRIVE"},{"TONE","DECAY","SNAPPY","ATTACK","DRIVE"},
 {"PITCH","DECAY","TONE","DRIVE",""},{"PITCH","DECAY","TONE","DRIVE",""},{"PITCH","DECAY","TONE","DRIVE",""},{"PITCH","DECAY","TONE","DRIVE",""},
 {"PITCH","DECAY","TONE","DRIVE",""},{"PITCH","ATTACK","DECAY","DRIVE","SAMPLE"}};
const char *sd_kind_label(unsigned lane,unsigned kind){if(lane>=SD_LANES||kind>=SD_KINDS)return "";if(kind>=SK_LEVEL)return tail_labels[kind-SK_LEVEL];return voice_labels[lane<SD_SYNTH?lane:SL_SAMPLE][kind];}

/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef SYNDRM_DISPLAY_H
#define SYNDRM_DISPLAY_H
#include "control.h"
typedef struct {uint32_t type,x,y,w,h,color;char text[32];} ac_draw_command;
const ac_draw_command *ac_display_data(void);
unsigned ac_display_count(void);
unsigned ac_display_stride(void);
const uint8_t *ac_display_font(void);
void vd_begin(void);
void vd_text(unsigned,unsigned,const char *,unsigned);
void vd_number(unsigned,unsigned,int,unsigned);
void vd_rect(unsigned,unsigned,unsigned,unsigned,unsigned);
/* Animate-style screen layout (see Animate's display.c): brand palette, header
 * with accent bar, label/value rows with a position bar, legend and footer. */
enum {UI_BG=0x0841,UI_INK=0xF79F,UI_PURPLE=0xC1DF,UI_DEEP=0x486F,UI_ORANGE=0xE364,UI_MUTED=0xACD8,UI_DIM=0x5AAD,UI_SLATE=0x2946,UI_BEAT=0x3A0B};
enum {UI_ROW0=30,UI_ROWH=18,UI_LEGEND=186,UI_LEGEND2=204,UI_FOOT=224};
void ui_begin(void);
void ui_rect(unsigned x,unsigned y,unsigned w,unsigned h,unsigned color);
void ui_text(unsigned x,unsigned y,unsigned w,unsigned color,const char *s);
void ui_text_right(unsigned xr,unsigned y,unsigned max,unsigned color,const char *s);
void ui_format(char *text,int n);
void ui_fixed(char *text,float v,unsigned decimals);
void ui_number(unsigned x,unsigned y,unsigned w,unsigned color,int n);
void ui_header(const char *title,unsigned title_color,int lane,int page);
void ui_row(unsigned row,const char *label,const char *value,float v,float lo,float hi);
void ui_dots(unsigned x,unsigned y,unsigned count,unsigned current);
void ui_plot(unsigned mode,unsigned x,unsigned y,unsigned w,unsigned h,unsigned color);
void ui_rule(unsigned y);
#endif

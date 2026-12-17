/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef SYNDRM_CONTROL_H
#define SYNDRM_CONTROL_H
#include <stdint.h>
/* Keep the proven board's physical-button numbering. */
enum {AC_SHIFT,AC_PLAY,AC_REC,AC_ARP,AC_REPEAT,AC_SCALE,AC_CHORD,AC_GLOBE,
 AC_PATCH,AC_PARA,AC_FX,AC_SEQ,AC_OCT_DOWN,AC_OCT_UP,AC_LEFT,AC_RIGHT,AC_BUTTON_COUNT};
enum {V_SOUND,V_SEQUENCE,V_MASK,V_GLOBAL,V_FX,V_HOME,V_MIXER,V_MOD,AC_VIEW_VIS=255};
#endif

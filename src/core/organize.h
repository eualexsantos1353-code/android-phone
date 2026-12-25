/* Lumen: the streams' filter (Settings > Playback): which quality, only dubbed, no cinema copies, the largest file; and
   whether a title is an anime. The TV's own rules (etapa-87, 119) */
#ifndef SB_ORGANIZE_H
#define SB_ORGANIZE_H
#include "core/stremio.h"
int sfilter_on(void);
int sfilter_pass(const Stream *s);
int sfilter_is_anime(const char *type, const char *vid);
#endif

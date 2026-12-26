/* etapa-111: two Home rows from TMDB: "Top 10 today" (trending, each with how far it moved since yesterday)
   and "Coming soon" (films out in Brazil in the next weeks, each with its day) */
#ifndef SB_TOPROWS_H
#define SB_TOPROWS_H
#include "core/stremio.h"
int top10_items(ItemList *out); /* a copy (0: none yet; the first call asks, the board is rebuilt when it comes) */
int soon_items(ItemList *out);
int top10_kind(int kind, ItemList *out); /* Lumen: 1 the series' ten of the day, 2 the films' */
void toprows_refresh(void);
#endif

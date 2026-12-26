/* Lumen: the whole calendar: what comes out and when, of the three kinds: anime (core/anix.c, with the hour), the
   library's series (their episodes' dates) and films (the library's, and the popular ones opening in Brazil). And the
   bells: the titles whose episodes the phone tells about, app open or not (the Java side schedules them), and the next
   one of the widget. Main thread; nothing here waits. */
#ifndef SB_CALX_H
#define SB_CALX_H
#include "core/stremio.h"
typedef struct { Item it; double at; int timed, s, e, kind, mine; } CalEv; /* at: local moment; timed: its hour is known; kind 0 anime, 1 series, 2 film; mine: in the Library or started */
void calx_tick(void);                      /* once a frame */
unsigned calx_gen(void);                   /* moves when the list changed */
int  calx_all(const CalEv **out);          /* soonest first; -1: still on its way */
int  calx_day(double dayStart, const CalEv **out, int max); /* one day's: the person's own first */
int  calx_next(CalEv *out);                /* the next of the person's own; 0 none */
int  calx_today(ItemList *out, int kind);  /* Home's "Hoje": -1 every kind, else 0 anime, 1 series, 2 film; the badge says when */
void calx_line(const CalEv *e, char *out, size_t cap); /* "Anime · S2 E4" */
int  calx_bell(const char *id);
int  calx_bell_toggle(const Item *it);     /* 1: on */
void calx_refresh(void);
#endif

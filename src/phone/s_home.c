/* Home and Discover: the wordmark and the Settings gear, chips to narrow the rows (Series, Films, a list of the
   catalogs), a big card for one title, Continue Watching, then the catalogs of the installed addons as rows.
   Discover has the same rows without the big card. */
#include "core/profiles.h"
#include "ui/face.h"
#include "screens/whos.h"
#include "core/notify.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "phone/phone.h"
#include "core/taste.h"
#include "core/keys.h"
#include "core/i18n.h"
#include "core/json.h"
#include "ui/text.h"
#include "ui/img.h"
#include "ui/icon.h"
#include "ui/widgets.h"
#include "ui/palette.h"
#include "core/live.h"
#include "core/tmdb.h"
float ph_live_row(float y, Scroll *s, int rowIdx, HitFn focus, int focusedIdx); const Item *ph_live_band_item(int i); int ph_live_band(const Item **items);

#include "core/homeslots.h"
#include "core/store.h"
#define MAXR 128 /* every catalog its row, as the TV's board (40 left the rest of an account with many addons out) */
typedef struct { CatalogDef def; ItemList list; int got; Scroll s; int retries; double retryAt; int skipAt, skipAlt, more, paging; double pageAt; } HRow; /* skipAt..pageAt: the catalog's further pages, asked as the row is scrolled near its end (as the TVs') */ /* retryAt: no answer, asked again then (8, 20, 45 s) */
typedef struct { HRow rows[MAXR]; int n; ItemList cw, up; Scroll cws, ups, v; unsigned lib, gen; int filter, fr, fi; float lastY[MAXR + 2]; int heroRow; Timer1 in; Timer1 sw; int swDir; double loadAt; int waitTold; int ord[MAXR + 4], nord; unsigned ordKey; } Board; /* ord: the rows in the person's order (-2 Continue Watching, -5 Live TV, -4 Upcoming, i a catalog's row), hidden ones out */
static Board B[2]; /* Home, Discover */
/* Discover's spotlight: this year's films and the trending series, alternating, eight in all; it slides on by itself
   every 5 s (and by the finger), dots under it */
#define NFEAT 8
#include <time.h>
static struct { Item it[NFEAT]; int n, load, gotM, gotS; ItemList m, sr; Scroll s; int idx, dragged; double touchAt; Tween dotW[NFEAT]; signed char lab[NFEAT]; char why[NFEAT][140], vid[NFEAT][SB_VID]; } F; /* lab: why each is here (LB_*), its pill says it; why: the title it comes from; vid: the new episode Watch plays */
enum { LB_HOT, LB_EP, LB_BECAUSE, LB_DAY, LB_OUT };

/* the spotlight's picture kept while a page beside this one is shown (Settings, Library): swiped back to, it is there at
   once, never loaded again as it comes in (the pages' many posters would have pushed it out of the budget) */
static char keepUrl[600]; static int keepW, keepH, keepR, keepFit = 1;
void ph_home_keep(void) { if (keepUrl[0] && keepW > 0) img_get_shaped(keepUrl, keepW, keepH, keepR, keepFit); }
static int fb_of(const char *id);
static int feat_keep(const Item *it) { return it->id[0] && (it->background[0] || it->poster[0]); }
/* Lumen: Animes, Home's third kind (filter 3), the same page as Series and Movies: its rows from core/anix.c (behind, today,
   continuations) and core/anime.c (TMDB's five) */
#include "core/anix.h"
#include "core/anime.h"
#include "core/organize.h"
#define NAN_ (3 + ANIME_ROWS)
static ItemList anr[NAN_]; static double anrAt, anrFirst; static unsigned anrGen;
static const char *an_title(int k) { static const char *const t[3] = { "Voc\xc3\xaa est\xc3\xa1 atrasado", "Hoje", "Continua\xc3\xa7\xc3\xb5""es que voc\xc3\xaa perdeu" }; return k < 3 ? t[k] : T(anime_title(k - 3)); }
static void an_fill(void) { double now = app_now(); int full = !anrAt || now - anrAt > 60 || (anrGen != anix_gen() && now - anrAt > 0.6); static double q; if (!full && now - q < 1) return; q = now; if (full) { anrAt = now; anrGen = anix_gen(); }
  for (int i = 0; i < NAN_; i++) { if (!full && (i < 3 || anr[i].n)) continue; ItemList l; int n = i == 0 ? anix_behind(&l) : i == 1 ? anix_today(&l) : i == 2 ? anix_sequels(&l) : anime_items(i - 3, &l); if (n > 0) { taste_hide_list(&l); if (!anrFirst && i >= 3) anrFirst = now; } if (n > 0 || i < 3) { itemlist_clear(&anr[i]); if (n > 0) anr[i] = l; } } }
static int an_ready(void) { int k = 0; for (int i = 3; i < NAN_; i++) k += anr[i].n > 0; if (k >= 4 || (anrFirst > 0 && app_now() - anrFirst > 1.5)) return 1; static double w0, w1; if (app_now() - w1 > 2) w0 = app_now(); w1 = app_now(); return w1 - w0 > 4; } /* (nothing from TMDB in four seconds: with what there is) */
/* what is an anime, kept once known (the details' own cache is small: asked of it each time, a title would come and go) */
static struct { char id[24], type[16]; int st; } AV[256]; static int nAV; /* st 1 asked, 2 yes, 3 no */
static void an_meta(cJSON *m, void *ud) { int k = (int)(intptr_t)ud; if (m && k < nAV && AV[k].id[0]) AV[k].st = sfilter_is_anime(AV[k].type, AV[k].id) ? 2 : 3; }
static int an_is(const Item *it) { if (!strcmp(it->type, "anime")) return 1; if (strncmp(it->id, "tt", 2) || strlen(it->id) > 23) return sfilter_is_anime(it->type, it->id);
  int k = 0; while (k < nAV && strcmp(AV[k].id, it->id)) k++; if (k < nAV && AV[k].st > 1) return AV[k].st == 2;
  for (int i = 0; i < NAN_; i++) for (int q = 0; q < anr[i].n; q++) if (!strcmp(anr[i].items[q].id, it->id)) return 1;
  if (k == nAV) { if (nAV == 256) return sfilter_is_anime(it->type, it->id); nAV++; snprintf(AV[k].id, sizeof AV[k].id, "%.23s", it->id); snprintf(AV[k].type, sizeof AV[k].type, "%s", it->type); AV[k].st = 1; if (!sb_meta_cached(it->type, it->id)) sb_meta(it->type, it->id, an_meta, (void *)(intptr_t)k); }
  const cJSON *m = sb_meta_cached(it->type, it->id); if (m) AV[k].st = sfilter_is_anime(it->type, it->id) ? 2 : 3; return AV[k].st == 2; }
static int an_catalog(const CatalogDef *d) { if (!strcmp(d->type, "anime")) return 1; char s[400]; snprintf(s, sizeof s, "%s %.280s", d->title, d->path); for (char *c = s; *c; c++) if (*c >= 'A' && *c <= 'Z') *c += 32; return strstr(s, "anime") || strstr(s, "kitsu"); }
static int kind_item(int f, const Item *it) { return f == 0 ? 1 : f == 3 ? an_is(it) : !strcmp(it->type, f == 1 ? "series" : "movie"); }
static int kind_row(int f, const CatalogDef *d) { return f == 0 ? 1 : f == 3 ? an_catalog(d) : !strcmp(d->type, f == 1 ? "series" : "movie"); }
/* Lumen: why a title is in the spotlight, most personal first: a new episode of something followed, a premiere of
   something saved, one like the last title seen, the pick of the day; the rest are the rows' own (trending) */
#include "core/calx.h"
static struct { char seed[SB_ID], name[140]; Item it; int st; } BC[2]; static unsigned bcLib; static double bcAt; /* the like-the-last-seen ones: 0 from a film, 1 from a series; st 1 asked, 2 in, 3 none */
static void bc_got(ItemList *l, void *ud) { int k = (int)(intptr_t)ud & 1; BC[k].st = 3; if (!l) return; time_t t = time(NULL); struct tm m; localtime_r(&t, &m); Item *ok[5]; int n = 0;
  for (int i = 0; i < l->n && n < 5; i++) { Item *it = &l->items[i]; if (feat_keep(it) && !lib_get(it->id) && !taste_hidden(it->id)) ok[n++] = it; } if (n) { BC[k].it = *ok[m.tm_yday % n]; BC[k].it.tag[0] = 0; BC[k].st = 2; } itemlist_free(l); }
static void bc_tick(void) { if (app_now() < 6 || (bcLib == lib_version() && app_now() - bcAt < 600) || app_now() - bcAt < 5) return; bcLib = lib_version(); bcAt = app_now(); const cJSON *l, *best[2] = { 0 }; const char *bt[2] = { "", "" };
  cJSON_ArrayForEach(l, lib_all()) { const char *ty = js_str(l, "type", ""); int k = !strcmp(ty, "series"); if (!k && strcmp(ty, "movie")) continue; const char *w = js_str(js_obj(l, "state"), "lastWatched", ""); if (strlen(w) < 10 || !strncmp(w, "1970", 4) || strcmp(w, bt[k]) <= 0) continue; if (!k && !lib_movie_watched(l)) continue; best[k] = l; bt[k] = w; }
  for (int k = 0; k < 2; k++) if (best[k]) { const char *id = js_str(best[k], "_id", best[k]->string ? best[k]->string : ""); if (!sb_is_imdb(id) || !strcmp(BC[k].seed, id)) continue; memset(&BC[k], 0, sizeof BC[k]); snprintf(BC[k].seed, sizeof BC[k].seed, "%s", id); snprintf(BC[k].name, sizeof BC[k].name, "%.130s", js_str(best[k], "name", "")); BC[k].st = 1; taste_similar(k ? "series" : "movie", id, bc_got, (void *)(intptr_t)k); } }
static int same_day(double t) { time_t a = (time_t)t, n = time(NULL); struct tm x, y; localtime_r(&a, &x); localtime_r(&n, &y); return x.tm_year == y.tm_year && x.tm_yday == y.tm_yday; }
static int feat_find(const char *id) { for (int k = 0; k < F.n; k++) if (!strcmp(F.it[k].id, id)) return k; return -1; }
static int feat_lab_in(const char *id) { int k = feat_find(id); return k >= 0 && F.lab[k]; }
/* put at a place of the strip (one already there with less to say moves; full, the last goes) */
static void feat_put(const Item *it, int at, int lab, const char *why, const char *vid) { int k = feat_find(it->id); if (k >= 0) { if (F.lab[k] || k < at) { if (!F.lab[k]) { F.lab[k] = (signed char)lab; snprintf(F.why[k], sizeof F.why[k], "%s", why); snprintf(F.vid[k], sizeof F.vid[k], "%s", vid); } return; } } else { if (F.n == NFEAT) F.n--; k = F.n++; }
  if (at > F.n - 1) at = F.n - 1; for (; k > at; k--) { F.it[k] = F.it[k - 1]; F.lab[k] = F.lab[k - 1]; memcpy(F.why[k], F.why[k - 1], sizeof F.why[k]); memcpy(F.vid[k], F.vid[k - 1], sizeof F.vid[k]); }
  F.it[at] = *it; F.it[at].tag[0] = 0; F.lab[at] = (signed char)lab; snprintf(F.why[at], sizeof F.why[at], "%s", why); snprintf(F.vid[at], sizeof F.vid[at], "%s", vid); fb_of(it->id); }
static void feat_mine(Board *b, int *at) { int f = b->filter, n = 0;
  for (int i = 0; i < b->cw.n && n < 2; i++) { const Item *c = &b->cw.items[i]; if (!c->newEp || !feat_keep(c) || !kind_item(f, c) || feat_lab_in(c->id)) continue; double nw = 0; const cJSON *l = lib_get(c->id); if (l) notify_new(l, NULL, 0, &nw); int today = nw > 0 && same_day(nw); if (!today && nw > 0 && (double)time(NULL) - nw > 4 * 86400.0) continue; feat_put(c, (*at)++, LB_EP, today ? "hoje" : "", c->videoId); n++; }
  { const CalEv *e[40]; time_t t = time(NULL); struct tm m; localtime_r(&t, &m); m.tm_hour = m.tm_min = m.tm_sec = 0; m.tm_isdst = -1; int k = calx_day((double)mktime(&m), e, 40); n = 0; for (int i = 0; i < k && n < 2; i++) { if (!e[i]->mine || !lib_has(e[i]->it.id) || !(e[i]->kind == 2 || (e[i]->s == 1 && e[i]->e == 1)) || !feat_keep(&e[i]->it) || !kind_item(f, &e[i]->it) || feat_lab_in(e[i]->it.id)) continue; feat_put(&e[i]->it, (*at)++, LB_OUT, "", ""); n++; } }
  { int k = f == 2 ? 0 : f == 1 ? 1 : (BC[0].st == 2 && BC[1].st == 2 ? (int)(time(NULL) / 86400 % 2) : BC[1].st == 2); if (BC[k].st == 2 && kind_item(f, &BC[k].it) && !feat_lab_in(BC[k].it.id)) feat_put(&BC[k].it, (*at)++, LB_BECAUSE, BC[k].name, ""); }
  { extern int ph_foryou_n(int); extern const Item *ph_foryou_item(int); static int once; if (!once) { once = 1; taste_pick_moment(-1); } int have = 0; for (int i = 0; i < F.n; i++) have |= F.lab[i] == LB_DAY; int c = have ? 0 : ph_foryou_n(f); if (c > 0) { int lim = c < 12 ? c : 12; time_t t = time(NULL); struct tm m; localtime_r(&t, &m); const Item *d = ph_foryou_item((m.tm_yday * 7 + m.tm_year) % lim); if (d && feat_keep(d) && !feat_lab_in(d->id)) { Item c2 = *d; feat_put(&c2, (*at)++, LB_DAY, "", ""); } } } }
/* what came after the strip was made (the calendar, the like-this list): it goes in after the title being shown, never under it */
static void feat_late(Board *b) { static unsigned g; static int st0, st1; static double at; if (!F.n || F.s.drag || F.idx >= NFEAT - 2 || app_now() - at < 1) return; at = app_now(); if (g == calx_gen() + lib_version() && st0 == BC[0].st && st1 == BC[1].st) return; g = calx_gen() + lib_version(); st0 = BC[0].st; st1 = BC[1].st; int k = F.idx + 1; feat_mine(b, &k); }
static ItemList *ten_row(int f);
static void feat_from_rows(Board *b) { /* the spotlight from Home's own catalogs: the first titles of its rows, in turn */
  if (F.n) return; int at[MAXR] = { 0 }, any = 1;
  if (b->filter == 3) while (F.n < NFEAT && any) { any = 0; for (int i = 3; i < NAN_ && F.n < NFEAT; i++) { while (at[i] < anr[i].n && !feat_keep(&anr[i].items[at[i]])) at[i]++;
      if (at[i] < anr[i].n) { const Item *c = &anr[i].items[at[i]++]; int dup = 0; for (int k = 0; k < F.n; k++) dup |= !strcmp(F.it[k].id, c->id); if (!dup) { F.it[F.n] = *c; F.it[F.n++].tag[0] = 0; } any = 1; } } }
  if (b->filter == 3) { any = 0; if (F.n < 4) { ItemList *t = ten_row(3); for (int i = 0; i < t->n && F.n < NFEAT; i++) { int dup = !feat_keep(&t->items[i]); for (int k = 0; k < F.n; k++) dup |= !strcmp(F.it[k].id, t->items[i].id); if (!dup) { F.it[F.n] = t->items[i]; F.it[F.n].rank = 0; F.it[F.n++].tag[0] = 0; } } } } /* (TMDB's rows not there: the season's own) */
  while (F.n < NFEAT && any) { any = 0; for (int i = 0; i < b->n && F.n < NFEAT; i++) { HRow *r = &b->rows[i]; if (!r->got) continue; if (!kind_row(b->filter, &r->def)) continue; /* (Series or Movies chosen: only those) */
      while (at[i] < r->list.n && !feat_keep(&r->list.items[at[i]])) at[i]++;
      if (at[i] < r->list.n) { const Item *c = &r->list.items[at[i]++]; int dup = 0; for (int k = 0; k < F.n; k++) if (!strcmp(F.it[k].id, c->id)) dup = 1; if (!dup) F.it[F.n++] = *c; any = 1; } } }
  memset(F.lab, 0, sizeof F.lab); memset(F.why, 0, sizeof F.why); memset(F.vid, 0, sizeof F.vid); if (F.n) { int at = 0; feat_mine(b, &at); }
  if (F.n) { F.touchAt = app_now(); for (int i = 0; i < NFEAT; i++) tween_set(&F.dotW[i], i == 0 ? 34 : 12); for (int i = 0; i < F.n; i++) fb_of(F.it[i].id); } }
static void feat_act(int a, int b2) { if (b2 < 0 || b2 >= F.n) return; Item it = F.it[b2];
  if (a == 1) { DetailParams p; memset(&p, 0, sizeof p); p.it = it; if (F.vid[b2][0]) snprintf(p.it.videoId, sizeof p.it.videoId, "%s", F.vid[b2]); p.openStreams = 1; app_go(SCR_DETAIL, &p, 0); }
  else if (a == 2) { lib_toggle(&it); toast(lib_has(it.id) ? T("Added to Library") : T("Removed from Library"), 1600, NULL); app_refresh_boards(); }
  else app_open_item(&it); }
/* the spotlight, drawn at y: each title a page of the strip; returns its height */
/* a film's backdrop for other pages to show (Settings' previews): the spotlight's one, "" before it has any */
const char *ph_home_backdrop(char *out, size_t cap) { out[0] = 0; if (!F.n) return out; const Item *hi = &F.it[F.idx]; const cJSON *hm = sb_meta_cached(hi->type, hi->id); Item full; if (hm) sb_fill_item(&full, hm, hi->type); else full = *hi; const char *b = sb_bg_mid(&full, out, cap); if (b != out) snprintf(out, cap, "%s", b ? b : ""); return out; }
/* the titles of the spotlight, for Appearance's preview of "from the logo / artwork": i-th one's id, backdrop, logo, poster and name; the count */
int ph_home_demo(int i, Item *out, char *bg, size_t cap) { if (!F.n) return 0; i %= F.n; const Item *hi = &F.it[i]; const cJSON *hm = sb_meta_cached(hi->type, hi->id); Item full; if (hm) { sb_fill_item(&full, hm, hi->type); if (!full.poster[0]) snprintf(full.poster, sizeof full.poster, "%s", hi->poster); } else full = *hi;
  *out = full; const char *b = sb_bg_mid(&full, bg, cap); if (b != bg) snprintf(bg, cap, "%s", b ? b : ""); return F.n; }
static uint32_t disc_page(void) { if (!(PAGE & 0xffffffu)) return PAGE | 0xff000000u; /* (pure black stays black) */ return col_mix(PAGE | 0xff000000u, ACC | 0xff000000u, 0.18f); } /* Discover's page: tinted by the shown title's colour */
/* Series or Movies chosen (or All again): the spotlight's titles change; the picture shown stays until the new one's is
   in, then the new one comes over it, its words with it (no empty box, nothing popping in) */
static char swOld[600]; static double swReadyAt; static int swOn;
static void feat_switch(void) { if (F.n && keepUrl[0]) { snprintf(swOld, sizeof swOld, "%s", keepUrl); swOn = 1; swReadyAt = 0; } F.n = 0; F.idx = 0; F.s.pos = 0; F.s.vel = 0; F.touchAt = app_now(); }
static float sw_k(void) { if (!swOn) return 1; if (!swReadyAt) return 0; float k = (float)((app_now() - swReadyAt) / 0.4); if (k >= 1) { swOn = 0; swOld[0] = 0; return 1; } return k * k * (3 - 2 * k); }
/* Marinho e roxo (the reference): under the name, "Following" (the titles going on, as rounded squares) and the
   kinds as coloured chips (Films, Series, All) */
static Board *me(void);
static void seg_act(int a, int b2) { (void)b2; Board *b = me(); if (a < b->cw.n) app_open_item(&b->cw.items[a]); }
static void chip_act(int a, int b2) { (void)b2; Board *b = me(); if (b->filter == a) return; b->swDir = a > b->filter ? 1 : -1; b->filter = a; timer_start(&b->sw, 0.34f); }
static float mar_head(float y) { Board *b = me(); float x = PAD, sz = 132;
  text_draw("Seguindo", PAD, y, F_H2, 800, WHITE_A(255), -0.4f, 0, ALIGN_LEFT); y += text_line_height(F_H2) + 16;
  static const uint32_t rc[3] = { 0xff7b61ffu, 0xffff4757u, 0xffffb020u };
  for (int i = 0; i < b->cw.n && i < 6 && x < SB_W; i++) { const Item *it = &b->cw.items[i]; gfx_rrect(x, y, sz, sz, 36, RGB(0x16, 0x16, 0x2c)); gfx_ring(x, y, sz, sz, 36, 4, i < 3 ? rc[i] : WHITE_A(40));
    GLuint t = it->poster[0] ? img_get_shaped(it->poster, (int)sz - 16, (int)sz - 16, 28, 1) : 0; if (!t || !ph_picture(t, x + 8, y + 8, sz - 16, sz - 16, 28, WHITE_A(255))) ph_box(x + 8, y + 8, sz - 16, sz - 16, 28);
    hit_act(x, y, sz, sz, seg_act, i, 0); x += sz + 26; }
  if (!b->cw.n) { text_draw("Comece algo e ele aparece aqui", PAD, y + 40, F_SMALL, 500, WHITE_A(140), 0, 0, ALIGN_LEFT); }
  y += sz + 40; text_draw("Categorias", PAD, y, F_H2, 800, WHITE_A(255), -0.4f, 0, ALIGN_LEFT); y += text_line_height(F_H2) + 16;
  static const char *cl[3] = { "Filmes", "S\xc3\xa9ries", "Tudo" }; static const char *ci[3] = { "ph_film", "ph_tv", "ph_spark" }; static const int cf[3] = { 2, 1, 0 };
  static const uint32_t cb[3] = { 0xff3a2a14u, 0xff3a1420u, 0xff1e1a3au }, cfg[3] = { 0xffffb020u, 0xffff6b81u, 0xff9d8bffu }, cbd[3] = { 0xff6a4a1au, 0xff6a1a2au, 0xff33306au };
  x = PAD; for (int i = 0; i < 3; i++) { float tw = text_width(cl[i], F_SMALL + 2, 700, 0), w = tw + 44 + 40, h = 72; int on = b->filter == cf[i];
    gfx_rrect(x, y, w, h, 22, on ? (cfg[i] & 0x00ffffffu) | 0x55000000u : cb[i]); gfx_ring(x, y, w, h, 22, 2.5f, cbd[i]); icon_draw(ci[i], x + 20, y + h / 2 - 16, 32, cfg[i]);
    text_draw(cl[i], x + 62, y + (h - text_line_height(F_SMALL + 2)) / 2, F_SMALL + 2, 700, cfg[i], 0, 0, ALIGN_LEFT); hit_act(x, y, w, h, chip_act, cf[i], 0); x += w + 20; }
  return y + 72 + 36; }
/* Lumen: the spotlight's art from TMDB (its backdrop has no title written on it; the other source's often has, under our
   logo). Asked for all eight as they are chosen; which one a title uses is settled the first time it shows, never swapped after */
#include "core/net.h"
extern float gfx_tex_fade(GLuint t);
static struct { char id[SB_ID], url[200]; int st, use; } FB[24]; static int nFB; /* st 1 asked, 2 in, 3 none; use 1 the usual art, 2 TMDB's */
static void on_fb(int st, const unsigned char *b, size_t len, void *ud) { (void)len; char *id = ud; cJSON *j = st == 200 ? net_json(b) : NULL; const cJSON *a = js_arr(j, "movie_results"); if (!a || !cJSON_GetArraySize(a)) a = js_arr(j, "tv_results"); const char *bp = js_str(a ? cJSON_GetArrayItem(a, 0) : NULL, "backdrop_path", "");
  for (int i = 0; i < 24; i++) if (!strcmp(FB[i].id, id)) { FB[i].st = *bp ? 2 : 3; if (*bp) snprintf(FB[i].url, sizeof FB[i].url, "https://image.tmdb.org/t/p/w1280%.120s", bp); } net_json_free(j); free(id); }
static int fb_of(const char *id) { for (int i = 0; i < 24; i++) if (FB[i].id[0] && !strcmp(FB[i].id, id)) return i; if (!sb_is_imdb(id)) return -1; int k = nFB++ % 24; memset(&FB[k], 0, sizeof FB[k]); snprintf(FB[k].id, sizeof FB[k].id, "%s", id); FB[k].st = 1;
  char p[80], *c = strdup(id); snprintf(p, sizeof p, "/find/%.14s?external_source=imdb_id", id); if (!c || !tmdb_request(p, on_fb, c)) { free(c); FB[k].st = 3; } return k; }
static const char *feat_bg(const Item *full, char *buf, size_t cap, int shown) { int k = fb_of(full->id); if (k >= 0) { if (shown && !FB[k].use) FB[k].use = FB[k].st == 2 ? 2 : 1; if (FB[k].use == 2 || (!FB[k].use && FB[k].st == 2)) return FB[k].url; } return sb_bg_mid(full, buf, cap); }
/* the card's picture: until its own is in (and has faded in), the one shown before stays under it: never an empty grey card */
static char cardLast[600];
static void card_pic(GLuint t, const char *u, float x, float y, float w, float h, float r, int cur, float iw, float ih) { /* (iw, ih: as asked for, however large it is drawn) */ int in = t && gfx_tex_fade(t) >= 1; if (!in) { GLuint lo = cardLast[0] && (!u || strcmp(cardLast, u)) ? img_get_shaped(cardLast, (int)iw, (int)ih, (int)r, 1) : 0; if (lo) gfx_image(lo, x, y, w, h, 0, WHITE_A(255), 0, 0, 1, 1); else ph_box(x, y, w, h, r); }
  if (t) gfx_image(t, x, y, w, h, 0, WHITE_A(255), 0, 0, 1, 1); if (in && cur && u && strcmp(cardLast, u)) snprintf(cardLast, sizeof cardLast, "%s", u); }
/* the picture's foot into the page: eased, in steps (no line where it ends), a little dark under the words; a shade for the clock */
static void feat_foot(float x, float y, float w, float h, float dim) { uint32_t pg = disc_page(); if (dim > 0) gfx_rect(x, y, w, h, col_alpha(pg, 0.62f * dim)); gfx_rrect_v(x, 0, w, INS_T + 130, 0, BLACK_A(125), BLACK_A(0)); float g0 = y + h * 0.40f, gh = h * 0.60f; gfx_rrect_v(x, g0, w, gh, 0, BLACK_A(0), BLACK_A(120));
  for (int q = 0; q < 10; q++) { float u0 = q / 10.0f, u1 = (q + 1) / 10.0f, e0 = u0 * u0 * (3 - 2 * u0), e1 = u1 * u1 * (3 - 2 * u1); gfx_rrect_v(x, g0 + gh * u0, w, gh * (u1 - u0), 0, col_alpha(pg, e0), col_alpha(pg, e1)); } gfx_rect(x, y + h - 1, w, 40, pg); }
static void top_act(int a, int b) { (void)b; if (!a) ph_roleta_open(); else { extern void ph_anime_page(int); ph_anime_page(0); app_go(SCR_ANIME, NULL, 0); } }
/* the two at its top right, icons alone: the Roulette and the calendar */
#define TOPB 60.0f
static void feat_top(float y) { static const char *const ic[2] = { "tmd_surprise", "lm_cal" }; float ty = y + INS_T + 14; if (ty < -TOPB) return; for (int i = 0; i < 2; i++) { float x = SB_W - PAD - TOPB - (1 - i) * (TOPB + 14), pk = press_k(x, ty, TOPB, TOPB), sc = 1 - 0.08f * pk; gfx_scale_push(sc, sc, x + TOPB / 2, ty + TOPB / 2); gfx_rrect(x, ty, TOPB, TOPB, TOPB / 2, BLACK_A(110)); gfx_ring(x, ty, TOPB, TOPB, TOPB / 2, 1.5f, WHITE_A(58)); icon_draw(ic[i], x + TOPB / 2 - 17, ty + TOPB / 2 - 17, 34, WHITE_A(240)); gfx_scale_pop(); hit_act(x - 6, ty - 6, TOPB + 12, TOPB + 12, top_act, i, 0); } }
static void feat_pill(int i, float x, float y, float maxW) { int l = F.lab[i]; char t[200]; const Item *it = &F.it[i]; int film = !strcmp(it->type, "movie");
  if (l == LB_EP) snprintf(t, sizeof t, "Epis\xc3\xb3""dio novo%s%s", F.why[i][0] ? " " : "", F.why[i]); else if (l == LB_BECAUSE) snprintf(t, sizeof t, "Porque voc\xc3\xaa viu %s", F.why[i]); else if (l == LB_DAY) snprintf(t, sizeof t, "Sugest\xc3\xa3o do dia"); else if (l == LB_OUT) snprintf(t, sizeof t, "Estreou hoje \xc2\xb7 voc\xc3\xaa salvou"); else snprintf(t, sizeof t, "Em alta"); (void)film;
  int white = l == LB_EP || l == LB_OUT; float tw = fminf(text_width(t, F_SMALL, 700, 0), maxW - 40), w = tw + 40, h = 48, yy = y + (TOPB - h) / 2; gfx_rrect(x, yy, w, h, h / 2, white ? WHITE_A(242) : BLACK_A(120)); if (!white) gfx_ring(x, yy, w, h, h / 2, 1.5f, WHITE_A(50));
  text_draw(t, x + 20, yy + h / 2 - text_line_height(F_SMALL) / 2.0f, F_SMALL, 700, white ? RGB(14, 12, 20) : WHITE_A(240), 0, tw + 4, ALIGN_LEFT); }
static float feat_draw(float y) {
  float hh = SB_W * 1.02f + INS_T, W = SB_W; int wide = SB_W > SB_H, tab = ph_tabw(); if (wide) hh = SB_H * 0.74f; if (tab) hh = SB_H * 0.62f; /* (a tablet sideways: a big picture at the top; going down it slides away slower and dims, the rows come up over it) */
  float bh = tab ? W * 9 / 16 : hh, boff = tab ? clampf(bh * 0.35f - hh / 2, 0, bh - hh) : 0, py = tab && y < 0 ? y * 0.5f : y, gone = tab ? clampf(-y / (hh * 0.8f), 0, 1) : 0; /* (the band: the picture whole, framed a third of the way down where faces are, never cut through the middle) */ /* (sideways: shorter, its words up out of the bar's way) */ /* (sideways: the screen's height, not its width) */
  int card = !wide && !tab; /* Lumen (the prototype): upright, the spotlight is a big rounded card on the page, its words on its foot, Watch and + under them */
  float mh = card && ph_marinho() ? 84 : 0; hh += mh; /* Marinho e roxo: the name of the app over the card */
  float cX = PAD, cY = y + INS_T + 36 + mh, cW = W - 2 * PAD, cH = hh - INS_T - 36 - 70 - mh, cR = 44; if (card) { bh = cH; }
  int full_ = card && !(mh > 0); float cM = full_ ? PAD : 32; if (full_) { cX = 0; cY = y; cW = W; cH = W * 1.04f + INS_T; cR = 0; bh = cH; hh = cH + 24; } /* Lumen: the picture across the whole top, its foot melting into the page; going down it moves slower than the page and darkens; pulled down, it grows */
  float pull = full_ && y > 0 ? y : 0, dim = full_ ? clampf(-y / (cH * 0.85f), 0, 1) : 0, pcK = pull > 0 ? (cH + pull) / cH : 1, pcY = full_ ? (pull > 0 ? 0 : y - y * 0.42f) : cY, pcX = full_ ? cX - (pcK - 1) * cW / 2 : cX, pcW = cW * pcK, pcH = cH * pcK;
  if (mh > 0) { text_draw("lumen", PAD, y + INS_T + 30, F_H1, 800, ACC2 | 0xff000000u, -1.2f, 0, ALIGN_LEFT); }
  int ffit = wide && !tab ? 2 : 1; /* (a phone sideways: the poster's own top kept, cut from the bottom only; no notch on top there) */
  if (!F.n) { if (card) { if (full_) gfx_clip_push(0, 0, W, hh + y); GLuint oc = swOn && swOld[0] ? img_get_shaped(swOld, (int)cW, (int)cH, (int)cR, 1) : 0; if (!oc || !ph_picture(oc, pcX, pcY, pcW, pcH, cR, WHITE_A(255))) ph_box(cX, cY, cW, cH, cR); if (full_) { feat_foot(cX, cY, cW, cH, dim); feat_top(y); gfx_clip_pop(); } return hh; } /* Lumen: inside the card, never across the page */
    GLuint ot = swOn && swOld[0] ? img_get_shaped(swOld, (int)W, (int)bh, 0, ffit) : 0; gfx_clip_push(0, y, W, hh); if (ot) gfx_image(ot, 0, y - boff, W, bh, 0, WHITE_A(255), 0, 0, 1, 1); else ph_box(0, y, W, hh, 0); gfx_clip_pop(); return hh; } /* (the new titles not known yet: the picture shown before stays) */
  /* the strip: the finger moves it; let go, it settles on the page it was nearest (a flick goes one on); alone 5 s, it goes on */
  { static double drawnAt; if (drawnAt > 0 && app_now() - drawnAt > 0.3) F.touchAt += app_now() - drawnAt; drawnAt = app_now(); } /* (out of sight, its clock stops: back to it, as it was left, the one a page came from or goes back into still there) */
  ph_drag(0, y, W, hh - 120, &F.s, 0);
  if (F.s.drag) { F.dragged = 1; F.touchAt = app_now(); }
  else { if (F.dragged) { F.dragged = 0; float v = -F.s.vel; int to = (int)floorf(F.s.pos / W + 0.5f); if (v < -600 && F.s.pos / W < F.idx + 0.5f) to = F.idx + 1; else if (v > 600 && F.s.pos / W > F.idx - 0.5f) to = F.idx - 1; F.idx = to < 0 ? 0 : to >= F.n ? F.n - 1 : to; F.s.vel = 0; F.touchAt = app_now(); }
    if (app_now() - F.touchAt > 5) { F.idx = (F.idx + 1) % F.n; F.touchAt = app_now(); }
    float tgt = F.idx * W; F.s.pos += (tgt - F.s.pos) * clampf(phDt * 9, 0, 1); if (fabsf(tgt - F.s.pos) < 0.5f) F.s.pos = tgt; }
  F.s.max = (F.n - 1) * W;
  { const Item *c = &F.it[F.idx]; accent_scope(c->id, c->poster, c->logo); } /* (not while drawn as a picture under another page: that page keeps its colour) */ /* the shown title's colour, for the whole page (as the user's colour setting allows; it fades over) */
  /* the titles crossfade as they change (a picture moves a little, never cut by its neighbour's edge): the pictures, the nearest last */
  int ord[NFEAT], no = 0; for (int i = 0; i < F.n; i++) { float d = fabsf((i * W - F.s.pos) / W); if (d < 1) ord[no++] = i; } for (int a1 = 1; a1 < no; a1++) for (int b1 = a1; b1 > 0 && fabsf(ord[b1] * W - F.s.pos) > fabsf(ord[b1 - 1] * W - F.s.pos); b1--) { int tq = ord[b1]; ord[b1] = ord[b1 - 1]; ord[b1 - 1] = tq; }
  gfx_clip_push(0, y < 0 || full_ ? 0 : y, W, y < 0 || full_ ? hh + y : hh); /* (scrolled down: it ends where the spotlight ends, never below it) */
  float swk = 1; if (swOn) { /* the picture before, under the new one until it has come in */
    int iw = card ? (int)cW : (int)W, ih = card ? (int)cH : (int)bh, ir = card ? (int)cR : 0, fi = card ? 1 : ffit; /* Lumen: the card's own cut (the page-wide one spilled out behind it as Series or Movies was chosen) */
    GLuint ot = swOld[0] ? img_get_shaped(swOld, iw, ih, ir, fi) : 0; if (ot && card) ph_picture(ot, pcX, pcY, pcW, pcH, cR, WHITE_A(255)); else if (ot) gfx_image(ot, 0, y - boff, W, bh, 0, WHITE_A(255), 0, 0, 1, 1);
    if (!swReadyAt) { const Item *hi = &F.it[F.idx]; const cJSON *hm = sb_meta_cached(hi->type, hi->id); Item full; if (hm) sb_fill_item(&full, hm, hi->type); else full = *hi; char nb[600]; const char *bg = card ? feat_bg(&full, nb, sizeof nb, 0) : sb_bg_mid(&full, nb, sizeof nb);
      if (!bg || !*bg || img_get_shaped(bg, iw, ih, ir, fi) || img_shaped_failed(bg, iw, ih, ir, fi)) swReadyAt = app_now(); }
    swk = sw_k(); }
  gfx_opacity_push(swk);
  { float f = clampf(F.s.pos / W, 0, (float)(F.n - 1)); int i0 = (int)floorf(f); if (i0 > F.n - 1) i0 = F.n - 1; float t = f - i0; t = t * t * (3 - 2 * t); /* the one going under, the next over it fading in: never an edge between them */
    for (int q = 0; q < 2; q++) { int i = i0 + q; if (i >= F.n || (q == 1 && t < 0.003f)) continue; const Item *hi = &F.it[i]; char buf[600];
      const cJSON *hm = sb_meta_cached(hi->type, hi->id); Item full; if (hm) { sb_fill_item(&full, hm, hi->type); if (!full.poster[0]) snprintf(full.poster, sizeof full.poster, "%s", hi->poster); } else full = *hi;
      const char *bg = card ? feat_bg(&full, buf, sizeof buf, 1) : sb_bg_mid(&full, buf, sizeof buf); GLuint tx = bg && *bg ? (card ? img_get_shaped(bg, (int)cW, (int)cH, (int)cR, 1) : img_get_shaped(bg, (int)W, (int)bh, 0, ffit)) : 0; if (i == F.idx && bg) { snprintf(keepUrl, sizeof keepUrl, "%s", bg); keepW = card ? (int)cW : (int)W; keepH = card ? (int)cH : (int)bh; keepFit = card ? 1 : ffit; keepR = card ? (int)cR : 0; } float k = q ? 1.05f - 0.05f * t : 1 + 0.03f * t; /* the old one drifts a little closer, the new settles in */
      gfx_opacity_push(q ? t : 1); if (card) k = 1; /* (the card keeps its size: grown, the one before showed as a border round the new one) */ gfx_scale_push(k, k, W / 2, y + hh / 2); if (card) card_pic(tx, bg, pcX, pcY, pcW, pcH, cR, i == F.idx, cW, cH); else if (!tx || !ph_picture(tx, 0, py - boff, W, bh, 0, WHITE_A((int)(255 * (1 - 0.7f * gone))))) ph_box(0, y, W, hh, 0); gfx_scale_pop(); gfx_opacity_pop(); } }
  { int nx = (F.idx + 1) % F.n; if (nx != F.idx) { const Item *ni = &F.it[nx]; const cJSON *nm = sb_meta_cached(ni->type, ni->id); Item nf; if (nm) sb_fill_item(&nf, nm, ni->type); else nf = *ni; char nb[600]; const char *nbg = card ? feat_bg(&nf, nb, sizeof nb, 0) : sb_bg_mid(&nf, nb, sizeof nb); if (card) { const TmdbLoc *NL = tmdb_loc(ni->type, ni->id, 1); char lb[600]; const char *lg = NL && NL->logo && *NL->logo ? NL->logo : tmdb_state(ni->type, ni->id, 1) == TMDB_PENDING ? "" : sb_logo_of(&nf, lb, sizeof lb); float as; if (lg && *lg) img_get(lg, (int)(cW * 0.62f), 110, &as); } /* (its words and its logo too: in place when its turn comes) */
    if (nbg && *nbg) { if (card) img_get_shaped(nbg, (int)cW, (int)cH, (int)cR, 1); else img_get_shaped(nbg, (int)W, (int)bh, 0, ffit); } } } /* the next title's picture asked ahead: on a big screen it takes a moment, and it is there when its turn comes */
  gfx_opacity_pop();
  { int i = 0; float px = 0; (void)i; (void)px;
    if (full_) feat_foot(cX, cY, cW, cH, dim); else if (card) { gfx_rrect_v(cX, cY + cH * 0.38f, cW, cH * 0.62f, cR, BLACK_A(0), BLACK_A(235)); gfx_ring(cX, cY, cW, cH, cR, 1, WHITE_A(22)); } /* (the card: dark at its foot for its words) */
    else { gfx_rrect_v(0, y, W, INS_T + 120, 0, BLACK_A(120), BLACK_A(0)); { uint32_t pg = disc_page(); float g0 = y + hh * 0.30f, gh = hh * 0.62f; /* into the page: eased in eight steps (no edge where a straight fade ends, whatever the picture), solid for the last part */
      for (int q = 0; q < 8; q++) { float u0 = q / 8.0f, u1 = (q + 1) / 8.0f, e0 = u0 * u0 * (3 - 2 * u0), e1 = u1 * u1 * (3 - 2 * u1); gfx_rrect_v(0, g0 + gh * u0, W, gh * (u1 - u0), 0, col_alpha(pg, e0), col_alpha(pg, e1)); /* (edge to edge: an overlap would show as a line) */ }
      gfx_rect(0, g0 + gh, W, hh - (g0 + gh - y) + 2, pg); } }
    if (wide) { uint32_t pg2 = disc_page(); for (int q = 0; q < 8; q++) { float u0 = q / 8.0f, u1 = (q + 1) / 8.0f, e0 = 1 - u0 * u0 * (3 - 2 * u0), e1 = 1 - u1 * u1 * (3 - 2 * u1); gfx_rrect_h(W * 0.62f * u0, y, W * 0.62f * (u1 - u0), hh, 0, col_alpha(pg2, 0.62f * e0), col_alpha(pg2, 0.62f * e1)); } } /* in the page's own colour: where it meets the page there is nothing to see */ /* sideways, as on the TV: a shade from the left that its words sit on */
  }
  /* its words: they move a little more and fade quicker */
  for (int q = 0; q < no; q++) { int i = ord[q]; float px = i * W - F.s.pos, al = clampf(1 - fabsf(px) / W * 1.6f, 0, 1); if (al <= 0.01f) continue; const Item *hi = &F.it[i]; char buf[600]; (void)buf;
    const cJSON *hm = sb_meta_cached(hi->type, hi->id); Item full; if (hm) { sb_fill_item(&full, hm, hi->type); if (!full.poster[0]) snprintf(full.poster, sizeof full.poster, "%s", hi->poster); } else full = *hi;
    if (card) gfx_clip_push(cX, cY, cW, cH); gfx_opacity_push(al * swk); gfx_offset_push(px * (card ? 0.10f : 0.4f), 0); /* (the card: its words move a little and never past its edge) */
    const TmdbLoc *TL = tmdb_loc(hi->type, hi->id, 1); /* Lumen: titulo, sinopse, generos e logo no idioma do app */
    float lw = wide ? W * 0.34f : W * 0.64f, lh = wide ? 170 : 130, ly = wide ? y + hh - 96 - (lh + 60 + 3 * 32) : y + hh - 390, tw0 = wide ? W * 0.42f : W - 2 * PAD, cx = wide ? PAD + 20 : W / 2;
    if (tab) { lw = W * 0.30f; lh = 190; tw0 = W * 0.40f; cx = PAD + 36; ly = y + hh - 70 - (lh + 14 + 34 + 12 + 3 * 34); } /* a tablet sideways: a column of its own on the left, its words larger */ int al0 = wide || card ? ALIGN_START : ALIGN_CENTER; if (card) { lw = cW * 0.62f; lh = 110; cx = cX + cM; tw0 = cW - 2 * cM; ly = cY + cH - 32 - 64 - 24 - 34 - 12 - lh; } /* sideways: bottom left over the picture, as on the TV; upright: centred */ char lb[600]; const char *logo = sb_logo_of(&full, lb, sizeof lb); float asp = 0; int lwait = card && !(TL && TL->logo && *TL->logo) && tmdb_state(hi->type, hi->id, 1) == TMDB_PENDING && app_now() - F.touchAt < TMDB_WAIT_PAGE; if (TL && TL->logo && *TL->logo) logo = TL->logo; else if (lwait) logo = NULL; /* (its name in the app's language on its way: the English one never flashes first) */
    const char *hname = TL && TL->name && *TL->name ? TL->name : hi->name;
    GLuint lt = logo && *logo ? img_get(logo, (int)lw, (int)lh, &asp) : 0;
    if (lt && asp > 0) { float w = lw, h = w / asp; if (h > lh) { h = lh; w = h * asp; } gfx_image(lt, wide || card ? cx : W / 2 - w / 2, ly + lh - h, w, h, 0, WHITE_A(255), 0, 0, 1, 1); }
    else if (!lwait && (!(logo && *logo) || img_failed(logo))) text_draw_wrapped(hname, cx, ly + lh - 108, wide || card ? tw0 : W - 2 * PAD, 2, F_H1, 800, TXT, -0.6f, al0, 54); /* (the name only when there is no logo) */
    { char g[200]; const char *kind = !strcmp(hi->type, "series") ? T("Series") : T("Film"); if (card) snprintf(g, sizeof g, "%s", !strcmp(hi->type, "series") ? T("One series") : T("Film")); else snprintf(g, sizeof g, "%s  \xc2\xb7  %s", F.lab[i] == LB_DAY ? T("Pick of the day") : T("Trending now"), kind); /* (the card: its pill says it already) */ const cJSON *gg; int k = 0; if (TL && TL->ngenres) { for (; k < TL->ngenres && k < 2; k++) { size_t l = strlen(g); snprintf(g + l, sizeof g - l, "  \xc2\xb7  %s", TL->genres[k]); } } else cJSON_ArrayForEach(gg, js_arr(hm, "genres")) if (cJSON_IsString(gg) && k < 2) { size_t l = strlen(g); snprintf(g + l, sizeof g - l, "  \xc2\xb7  %s", gg->valuestring); k++; }
      { const char *rt = js_str(hm, "imdbRating", ""); if (*rt) { size_t l = strlen(g); snprintf(g + l, sizeof g - l, "  \xc2\xb7  IMDb %s", rt); } }
      text_draw(g, cx, ly + lh + 14, tab ? F_SMALL + 3 : F_SMALL, 600, WHITE_A(205), 0.2f, tw0, al0); }
    if (card) { /* the pill on top (the pick of the day, or trending), Watch and + at the foot */
      if (full_) feat_pill(i, PAD, y + INS_T + 14, W - 2 * PAD - 2 * (TOPB + 14) - 12); else { const char *up = F.lab[i] == LB_DAY ? T("PICK OF THE DAY") : T("TRENDING NOW"); /* (capitals from the translation: accents kept) */
      float pw = text_width(up, F_TINY, 800, 1.2f) + 28, ph = text_line_height(F_TINY) + 14; gfx_rrect(cX + 24, cY + 24, pw, ph, ph / 2, BLACK_A(150)); text_draw(up, cX + 38, cY + 31, F_TINY, 800, ACC2 | 0xff000000u, 1.2f, 0, ALIGN_LEFT); }
      float by = cY + cH - 32 - 64, bw = cW - 2 * cM - 64 - 16; int p1 = ph_pressed(cX + cM, by, bw, 64), p2 = ph_pressed(cX + cM + bw + 16, by, 64, 64);
      gfx_rrect(cX + cM, by, bw, 64, 22, p1 ? WHITE_A(220) : WHITE_A(245)); icon_draw("play", cX + cM + bw / 2 - 70, by + 18, 28, BLACK_A(230)); text_draw(T("Watch"), cX + cM + bw / 2 - 32, by + 32 - text_line_height(F_BODY) / 2.0f, F_BODY, 800, BLACK_A(230), 0, 0, ALIGN_LEFT);
      gfx_rrect(cX + cM + bw + 16, by, 64, 64, 22, p2 ? WHITE_A(60) : BLACK_A(120)); gfx_ring(cX + cM + bw + 16, by, 64, 64, 22, 1, WHITE_A(60)); icon_draw(lib_has(hi->id) ? "ph_lib" : "ph_plus", cX + cM + bw + 16 + 18, by + 18, 28, WHITE_A(235));
      if (i == F.idx) { hit_act(cX + cM, by, bw, 64, feat_act, 1, i); hit_act(cX + cM + bw + 16, by, 64, 64, feat_act, 2, i); } }
    else { const char *d = TL && TL->overview && *TL->overview ? TL->overview : js_str(hm, "description", hi->description); if (d && *d) { if (tab) text_draw_wrapped(d, cx, ly + lh + 14 + 34 + 12, tw0 - 20, 3, F_BODY - 1, 400, WHITE_A(210), 0, al0, 34); else text_draw_wrapped(d, cx, ly + lh + 60, tw0 - 20, 3, F_SMALL + 1, 400, WHITE_A(200), 0, al0, 32); } } /* its story, under it */
    if (i == F.idx) { if (full_) hit_act(cX, cY + INS_T + 14 + TOPB + 8, cW, cH - 32 - 64 - 16 - INS_T - 22 - TOPB, feat_act, 0, i); else if (card) hit_act(cX, cY, cW, cH - 32 - 64 - 16, feat_act, 0, i); else hit_act(0, y + INS_T + 60, W, hh - 120 - INS_T, feat_act, 0, i); }
    gfx_offset_pop(); gfx_opacity_pop(); if (card) gfx_clip_pop(); }
  if (full_) feat_top(y);
  gfx_clip_pop();
  /* the dots: the one shown long, the others small, gliding */
  { float dy = full_ ? cY + cH + 2 : card ? cY + cH + 26 : y + hh - 34, tot = 0; for (int i = 0; i < F.n; i++) { tween_to(&F.dotW[i], i == F.idx ? 34 : 12, 0.3f, EASE_WEB); tween_tick(&F.dotW[i], phDt); tot += F.dotW[i].v + 10; } tot -= 10;
    float dx = W / 2 - tot / 2; for (int i = 0; i < F.n; i++) { float w = F.dotW[i].v, on = clampf((w - 12) / 22, 0, 1); gfx_rrect(dx, dy, w, 12, 6, col_mix(WHITE_A(80), WHITE_A(240), on)); if (i == F.idx && app_now() - F.touchAt < 5 && !F.s.drag) { float f = (float)((app_now() - F.touchAt) / 5); gfx_clip_push(dx, dy - 1, w * f, 14); gfx_rrect(dx, dy, w, 12, 6, ACC2 | 0xff000000u); gfx_clip_pop(); } /* (the whole dot revealed from its start: never a rounded shape narrower than its rounding) */ dx += w + 10; } } /* (the one shown fills up until it moves on) */
  if (mh > 0) { float sy = y + hh + 10; return hh + 10 + (mar_head(sy) - sy); } /* Marinho e roxo: Following and the kinds under the card */
  return hh;
}
static Board *me(void) { return &B[0]; } /* (one board: Home) */
/* a Home row's titles as Home has them now, by its slot (Arrange rows draws each row with its own posters): kind 0
   Continue Watching, 1 Upcoming, 2 Live TV, 3 a catalog by its key ("c:" + its catalog's key, as core/homeslots.c) */
int ph_home_slot_items(int kind, const char *key, const Item **items) { Board *b = &B[0]; *items = NULL;
  if (kind == 0) { *items = b->cw.items; return b->cw.n; } if (kind == 1) { *items = b->up.items; return b->up.n; }
  if (kind == 2) { extern int ph_live_band(const Item **); return ph_live_band(items); }
  if (kind == 4) { extern int ph_foryou_items(const Item **); return ph_foryou_items(items); }
  for (int i = 0; i < b->n; i++) { char k[80]; snprintf(k, sizeof k, "c:%.76s", b->rows[i].def.key[0] ? b->rows[i].def.key : b->rows[i].def.url); if (!strcmp(k, key)) { *items = b->rows[i].list.items; return b->rows[i].list.n; } }
  return 0; }
static void lib_rows(Board *b) { itemlist_clear(&b->cw); lib_cw_items(&b->cw); itemlist_clear(&b->up); notify_upcoming(&b->up); b->lib = lib_version(); } /* Continue Watching (new episodes too) and Upcoming: from the library */

static void got_row(ItemList *l, int cached, void *ud) { (void)cached; unsigned tag = (unsigned)(uintptr_t)ud; Board *b = &B[tag >> 24]; int i = (tag >> 8) & 255; if ((tag & 255) != (b->gen & 255) || i >= b->n || !l) { if (l) itemlist_free(l); return; }
  HRow *r = &b->rows[i]; if (getenv("SB_HOMEDBG")) fprintf(stderr, "[home] %s: %d titles came (total %d, skip %d)\n", r->def.title, l->n, l->total, r->def.skip); /* (development) */ if (l->n > 0) taste_hide_list(l); /* (Not for me: out of every row, as the TVs') */ if (!l->n && l->total < 0 && !r->list.n && r->retries < 3) { static const double W[3] = { 8, 20, 45 }; r->retryAt = app_now() + W[r->retries]; r->retries++; itemlist_free(l); fprintf(stderr, "[home] %s: no answer, asked again in %.0f s\n", r->def.title, W[r->retries - 1]); return; } /* (an addon that makes its lists on demand: a slow first answer is not the end of the row) */
  if (!l->n && !r->got) fprintf(stderr, "[home] %s: answered with nothing (row hidden)\n", r->def.title); /* (a catalog empty here: a region's, a service the account lacks) */
  if (l->n > 0 || !r->got) { int got = l->n; itemlist_clear(&r->list); r->list = *l; free(l); r->skipAt = got; r->skipAlt = r->list.total > got ? r->list.total : 0; r->more = r->def.skip && r->list.n > 0; r->paging = 0; } else itemlist_free(l); r->got = 1; }
/* a further page of a row's catalog (the first brought 16): added at its end, the titles already there skipped; a page
   that brings nothing new, or says there is no more, ends it; a failed one is asked again 10 s later */
static void on_page(ItemList *l, int more, void *ud) { unsigned tag = (unsigned)(uintptr_t)ud; Board *b = &B[tag >> 24]; int i = (tag >> 8) & 255;
  if ((tag & 255) != (b->gen & 255) || i >= b->n) { if (l) itemlist_free(l); return; }
  HRow *r = &b->rows[i]; if (!r->paging) { if (l) itemlist_free(l); return; } r->paging = 0; if (!l) { r->pageAt = app_now() + 10; return; }
  int got = l->n; taste_hide_list(l); int add = 0; Item *grow = realloc(r->list.items, (size_t)(r->list.n + l->n + 1) * sizeof(Item));
  if (grow) { r->list.items = grow; for (int k = 0; k < l->n; k++) { int dup = 0; for (int j = 0; j < r->list.n && !dup; j++) dup = !strcmp(r->list.items[j].id, l->items[k].id); if (!dup && l->items[k].id[0]) r->list.items[r->list.n++] = l->items[k], add++; } }
  if (!add && got && r->skipAlt > r->skipAt) { r->skipAt = r->skipAlt; r->skipAlt = 0; itemlist_free(l); r->paging = 1; sb_catalog_page(&r->def, r->skipAt, on_page, ud); return; } /* (the same titles again: this addon pages by its own size) */
  r->skipAlt = 0; r->skipAt += l->total > got ? l->total : got; if (!got || !add || more == 0 || r->list.n >= 1000) r->more = 0;
  if (getenv("SB_HOMEDBG")) fprintf(stderr, "[home] page of %s: %d new, %d in the row%s\n", r->def.title, add, r->list.n, r->more ? "" : " (the end)");
  itemlist_free(l); }
static void row_more(Board *b, int i) { HRow *r = &b->rows[i]; float view = SB_W; /* (scrolled to within a screen and a half of the row's end: its next page) */
  if (!r->more || r->paging || app_now() < r->pageAt || r->s.max <= 0 || r->s.pos < r->s.max - view * 1.5f) return;
  r->paging = 1; sb_catalog_page(&r->def, r->skipAt, on_page, (void *)(uintptr_t)(((unsigned)(b - B) << 24) | ((unsigned)i << 8) | (b->gen & 255))); }
/* the person's order of Home's rows (homeLayout, the same rule as the TVs': core/homeslots.c); none saved: the phone's
   own (Continue Watching, Live TV, Upcoming, then the catalogs) */
static unsigned lay_key(void) { const char *l = store_get("homeLayout", ""); unsigned h = 2166136261u; for (; *l; l++) h = (h ^ (unsigned char)*l) * 16777619u; return h ^ (unsigned)live_catalogs(); }
static void home_order(Board *b) { b->ordKey = lay_key(); b->nord = 0; const char *lay = store_get("homeLayout", "");
  if (b == &B[1] || !*lay) { b->ord[b->nord++] = -2; if (b == &B[0] && SB_TASTE_ROW) b->ord[b->nord++] = -6; b->ord[b->nord++] = -5; b->ord[b->nord++] = -4; for (int i = 0; i < b->n; i++) b->ord[b->nord++] = i; return; } /* (For you after Continue Watching: the phone's one new row) */
  static CatalogDef defs[MAXR]; static HomeSlot sl[MAXR + 3]; for (int i = 0; i < b->n; i++) defs[i] = b->rows[i].def;
  int n = home_slots(sl, MAXR + 3, defs, b->n, live_catalogs() > 0), live = 0;
  int fyIn = strstr(lay, "\"fy\"") != NULL; /* (For you: on on the phone unless the order says it is hidden; the TVs keep it off until turned on) */
  for (int i = 0; i < n && b->nord < MAXR + 4; i++) { if (sl[i].kind == 2) live = 1; if (sl[i].hidden && !(sl[i].kind == 4 && !fyIn)) continue; b->ord[b->nord++] = sl[i].kind == 0 ? -2 : sl[i].kind == 1 ? -4 : sl[i].kind == 2 ? -5 : sl[i].kind == 4 ? -6 : sl[i].d; }
  if (!live) { int hid = 0; for (int i = 0; i < n; i++) if (sl[i].kind == 2 && sl[i].hidden) hid = 1; if (!hid && b->nord < MAXR + 4) { memmove(b->ord + 2, b->ord + 1, sizeof(int) * (size_t)(b->nord - 1)); b->ord[1] = -5; b->nord++; } } } /* (no live catalogs: its row asks for one) */
static unsigned adSig; /* (the addons on when the rows were last made) */
static void load(Board *b, int disc) { adSig = sb_addons_sig();
  static CatalogDef defs[MAXR]; int n = disc ? /* (static: 128 of them, each with its addon's whole address, too big for the stack) */ sb_disc_defs(defs, MAXR) : sb_home_defs(defs, MAXR);
  { int k = 0; for (int i = 0; i < n; i++) if (!live_type(defs[i].type)) defs[k++] = defs[i]; n = k; } /* Lumen celular: no TV: live catalogs never rows */ /* the live catalogs: in the Live TV row's All channels, not as rows of posters */
  for (int i = 0; i < b->n; i++) itemlist_clear(&b->rows[i].list); memset(b->rows, 0, sizeof b->rows); b->n = n; b->gen++;
  for (int i = 0; i < n; i++) { b->rows[i].def = defs[i]; b->rows[i].retries = 0; b->rows[i].retryAt = 0; sb_catalog(&b->rows[i].def, got_row, (void *)(uintptr_t)((disc << 24) | (i << 8) | (b->gen & 255))); }
  lib_rows(b); home_order(b); b->fr = -1; (void)disc; F.n = 0; b->loadAt = app_now(); b->waitTold = 0; fprintf(stderr, "[home] %d rows asked\n", n);
}
static const Item *hero_item(Board *b) { for (int i = 0; i < b->n; i++) if (b->rows[i].list.n > 0 && kind_row(b->filter, &b->rows[i].def)) { b->heroRow = i; return &b->rows[i].list.items[0]; } return NULL; }
#include "core/anime.h"
#include "core/toprows.h"
#include "core/releases.h"
#include "core/later.h"
/* Lumen: the TV's own rows: 0 Top 10, 1 New releases, 2 Watch later (read again every two seconds) */
static ItemList *own_row(int k) { static ItemList l[3]; static double at[3]; if (!at[k] || app_now() - at[k] > 2) { at[k] = app_now(); ItemList n; int c = k == 0 ? top10_items(&n) : k == 1 ? releases_items(&n) : later_items(&n); itemlist_clear(&l[k]); if (c > 0) l[k] = n; } return &l[k]; }
void board_anime_ready(void) { } /* (the TV rebuilds its Anime page; here the row reads it each time) */
static ItemList *anime_row_k(int k) { static ItemList al[2]; static double at[2]; if (!at[k] || app_now() - at[k] > 2) { at[k] = app_now(); ItemList n; if (anime_items(k, &n) > 0) { itemlist_clear(&al[k]); al[k] = n; } } return &al[k]; }
/* Lumen: Hoje (anime, series and films of today), the ten of the day and the new releases, each of the kind chosen */
static ItemList *day_row(int f) { static ItemList l; static int key = -1; static unsigned g; static double at; if (key != f || g != calx_gen() || app_now() - at > 30) { key = f; g = calx_gen(); at = app_now(); ItemList n; int c = calx_today(&n, f == 0 ? -1 : f == 1 ? 1 : f == 2 ? 2 : 0); if (c <= 0) itemlist_clear(&n); else taste_hide_list(&n); itemlist_clear(&l); l = n; } return &l; }
static ItemList *ten_row(int f) { static ItemList l[4]; static double at[4]; if (at[f] && app_now() - at[f] < 2) return &l[f]; at[f] = app_now(); ItemList n; memset(&n, 0, sizeof n); int c = 0;
  if (f == 0) c = top10_items(&n); else if (f < 3) c = top10_kind(f, &n); else { const ItemList *s = NULL; time_t t = time(NULL); struct tm m; localtime_r(&t, &m); int k = anix_season(m.tm_year + 1900, m.tm_mon / 3, 0, &s); if (k > 0) { n.items = calloc(10, sizeof(Item)); for (int i = 0; n.items && i < k && n.n < 10; i++) if (s->items[i].id[0] && !taste_hidden(s->items[i].id)) { n.items[n.n++] = s->items[i]; } c = n.n; } }
  if (c > 0) { if (n.n > 10) n.n = 10; for (int i = 0; i < n.n; i++) { n.items[i].rank = i + 1; { char pre[8]; snprintf(pre, sizeof pre, "%d. ", i + 1); size_t pl = strlen(pre); if (!strncmp(n.items[i].name, pre, pl)) memmove(n.items[i].name, n.items[i].name + pl, strlen(n.items[i].name + pl) + 1); } /* (its place is drawn on the poster) */ if (f == 3) n.items[i].tag[0] = 0; } itemlist_clear(&l[f]); l[f] = n; } else itemlist_clear(&n); return &l[f]; }
static ItemList *new_row(int f) { static ItemList l; static int key = -1; static double at; if (f == 0) return own_row(1); if (key == f && app_now() - at < 2) return &l; key = f; at = app_now(); ItemList *a = own_row(1); itemlist_clear(&l); l.items = calloc((size_t)a->n + 1, sizeof(Item)); for (int i = 0; l.items && i < a->n; i++) if (!strcmp(a->items[i].type, f == 1 ? "series" : "movie")) l.items[l.n++] = a->items[i]; return &l; }
static ItemList cwF, upF; /* (Continue Watching and Upcoming of the kind chosen) */
static ItemList *anime_row(void) { return anime_row_k(0); }
static const Item *focused_item(void) { Board *b = me(); if (b->fr <= -20 && b->fr > -20 - NAN_) { ItemList *l = &anr[-20 - b->fr]; return b->fi < l->n ? &l->items[b->fi] : NULL; } if (b->fr == -13) { ItemList *o = day_row(b->filter); return b->fi < o->n ? &o->items[b->fi] : NULL; } if (b->fr == -8) { ItemList *o = ten_row(b->filter); return b->fi < o->n ? &o->items[b->fi] : NULL; } if (b->fr == -9) { ItemList *o = new_row(b->filter); return b->fi < o->n ? &o->items[b->fi] : NULL; } if (b->fr == -11) return b->fi < upF.n ? &upF.items[b->fi] : NULL; if (b->fr == -12) return b->fi < cwF.n ? &cwF.items[b->fi] : NULL; if (b->fr == -6) { extern const Item *ph_foryou_item(int); return ph_foryou_item(b->fi); } if (b->fr == -5) { ItemList *al = anime_row(); return b->fi < al->n ? &al->items[b->fi] : NULL; } if (b->fr <= -8 && b->fr >= -10) { ItemList *ow = own_row(-8 - b->fr); return b->fi < ow->n ? &ow->items[b->fi] : NULL; } if (b->fr == -7) { ItemList *aw = anime_row_k(1); return b->fi < aw->n ? &aw->items[b->fi] : NULL; } if (b->fr == -2) return b->cw.n > b->fi ? &b->cw.items[b->fi] : NULL; if (b->fr == -4) return b->up.n > b->fi ? &b->up.items[b->fi] : NULL; if (b->fr == -3) return hero_item(b); if (b->fr >= 0 && b->fr < b->n && b->fi < b->rows[b->fr].list.n) return &b->rows[b->fr].list.items[b->fi]; return NULL; }
static void focus(int r, int i) { Board *b = me(); b->fr = r; b->fi = i; const Item *it = focused_item(); if (it) { accent_tint_fetch(it->id, it->poster, it->logo); ph_logo_ahead(it); } } /* the title's colour is on its way before its page opens */
static void hero_act(int a, int b2) { (void)b2; Board *b = me(); const Item *it = hero_item(b); if (!it) return;
  if (a == 1) { if (!strcmp(it->type, "series")) { DetailParams p; memset(&p, 0, sizeof p); p.it = *it; p.openStreams = 1; app_go(SCR_DETAIL, &p, 0); } else ph_streams_show(it, it->id, NULL); }
  else if (a == 2) { lib_toggle(it); toast(lib_has(it->id) ? T("Added to Library") : T("Removed from Library"), 1600, NULL); app_refresh_boards(); }
  else { b->fr = -3; b->fi = 0; app_open_item(it); } }
static void filter_act(int a, int b2) { (void)b2; Board *b = me(); int nf = b->filter == a ? 0 : a; b->swDir = nf > b->filter ? 1 : -1; b->filter = nf; timer_start(&b->sw, 0.34f); } /* the rows slide in from the chip's side */
void board_reask_url_prefix(const char *pfx);
static void filter_set(int i, int b2) { (void)b2; Board *b = me(); int nf = i + 1; if (nf == b->filter) return; b->swDir = nf > b->filter ? 1 : -1; b->filter = nf; timer_start(&b->sw, 0.34f); }
static void ctx_act(int i, int b2) { filter_act(i + 1, b2); } /* (the lit one tapped again: everything) */
/* the categories, on Search now: their names, and Home taken to one */
int ph_home_cats(const char **nm, int *ix, int max) { Board *b = &B[0]; int n = 0; for (int i = 0; i < b->nord && n < max; i++) { int o = b->ord[i]; if (o >= 0 && o < b->n && b->rows[o].got && b->rows[o].list.n > 0) { nm[n] = T(b->rows[o].def.title); ix[n++] = o; } } return n; }
static int gotoCat = -1; static double gotoAt; void ph_home_goto_cat(int i) { Board *b = &B[0]; b->filter = 0; gotoCat = i; gotoAt = app_now(); }
static void sea_btn(int a, int b2) { (void)a; (void)b2; extern void ph_anime_page(int); ph_anime_page(1); app_go(SCR_ANIME, NULL, 0); }
static void title_btn(const char *t, float y, HitFn act) { float w = text_width(t, F_SMALL, 700, 0) + 36, x = SB_W - PAD - w, h = 44, pk = press_k(x, y, w, h); if (y > SB_H || y < -60) return; gfx_rrect(x, y, w, h, h / 2, WHITE_A((int)(22 + 24 * pk))); text_draw(t, x + 18, y + h / 2 - text_line_height(F_SMALL) / 2.0f, F_SMALL, 700, WHITE_A(230), 0, 0, ALIGN_LEFT); hit_act(x - 6, y - 4, w + 12, h + 8, act, 0, 0); }
/* pulled down past its top and let go: everything asked again, in place */
static double pullAt = -10; static int pullOn; static float pullMost;
static void home_refresh(void) { extern int sb_cat_force; pullAt = app_now(); pplat_haptic_k(HK_POP, 0.7f); sb_cat_force = 1; board_reask_url_prefix(""); sb_cat_force = 0; notify_refresh(); calx_refresh(); toprows_refresh(); releases_refresh(); anime_refresh(); sb_sync_soon(1); fprintf(stderr, "[home] pulled down: all asked again\n"); }
static void pull_tick(Scroll *v) { v->stopTop = !v->drag && v->pos > -0.5f; if (v->drag) { if (!pullOn) { pullOn = 1; pullMost = 0; } pullMost = v->pos; } else if (pullOn) { pullOn = 0; if (pullMost < -92 && app_now() - pullAt > 3) home_refresh(); } }
static void pull_draw(float pos) { float busy = (float)(app_now() - pullAt), k = pos < 0 ? clampf(-pos / 92, 0, 1) : 0, a = busy < 1.6f ? 1 : k; if (a <= 0.02f || (busy >= 1.6f && !pullOn && pullMost > -92)) return; float cx = SB_W / 2, cy = INS_T + 44, r = 32; gfx_opacity_push(a); gfx_rrect(cx - r, cy - r, 2 * r, 2 * r, r, BLACK_A(170)); if (busy < 1.6f) spinner(cx, cy, 14); else { if (k >= 1) gfx_ring(cx - r, cy - r, 2 * r, 2 * r, r, 3, ACC2 | 0xff000000u); icon_draw_rot("restart", cx - 16, cy - 16, 32, WHITE_A(240), k * 270); } gfx_opacity_pop(); }
/* the rows of the day, under Continue Watching */
static float day_rows(Board *b, float y) { static float k[4][3]; static Scroll s[4][3]; static int init; if (!init) { init = 1; for (int i = 0; i < 4; i++) for (int q = 0; q < 3; q++) k[i][q] = -1; } int f = b->filter; if (f < 0 || f > 3) f = 0;
  { extern float ph_junto_card(float); y += ph_junto_card(y); }
  if (!f) { extern float ph_year_banner(float); y += ph_year_banner(y); }
  y += row_draw_k("Hoje", day_row(f), 1, y, &s[f][0], -13, focus, b->fr == -13 ? b->fi : -1, &k[f][0]);
  static const char *const TT[4] = { "Top 10 de hoje", "Top 10 em S\xc3\xa9ries", "Top 10 em Filmes", "Top 10 em Animes" }; y += row_draw_k(TT[f], ten_row(f), 0, y, &s[f][1], -8, focus, b->fr == -8 ? b->fi : -1, &k[f][1]);
  if (f != 3) y += row_draw_k("Lan\xc3\xa7""amentos", new_row(f), 0, y, &s[f][2], -9, focus, b->fr == -9 ? b->fi : -1, &k[f][2]); return y; }

static void enter(const void *params) { (void)params; Board *b = me(); bg_clear(); if (!b->n || b->lib != lib_version() || (adSig && sb_addons_sig() != adSig)) load(b, 0); /* (made with other addons on: a switch or a toggle while away, its catalogs asked again) */ else lib_rows(b); { extern int app_entered_by_swipe; if (app_entered_by_swipe) b->in.on = 0; else timer_start(&b->in, 0.4f); } } /* swiped back to: already in place */
static void leave(void) {}
static void tick(float dt) { (void)dt; { double now = app_now(); for (int k = 0; k < 2; k++) { Board *bb = &B[k]; for (int i = 0; i < bb->n; i++) { HRow *r = &bb->rows[i]; if (r->retryAt > 0 && now >= r->retryAt) { r->retryAt = 0; sb_catalog(&r->def, got_row, (void *)(uintptr_t)((k << 24) | (i << 8) | (bb->gen & 255))); } } } } Board *b = me(); if (!b->waitTold && b->loadAt > 0 && app_now() - b->loadAt > 30) { b->waitTold = 1; int w = 0; char names[400] = ""; size_t k = 0; for (int i = 0; i < b->n; i++) if (!b->rows[i].got) { w++; if (k + 60 < sizeof names) k += (size_t)snprintf(names + k, sizeof names - k, "%s%s", k ? ", " : "", b->rows[i].def.title); } if (w) fprintf(stderr, "[home] after 30 s, %d of %d rows still unanswered: %s\n", w, b->n, names); } /* (a row that never answers: which) */ timer_tick(&b->sw, dt); if (b->lib != lib_version()) lib_rows(b); timer_tick(&b->in, dt); }
static void face_act(int a, int b) { (void)a; (void)b; pplat_haptic_k(HK_TICK, 0.5f); whos_open(0); }
static void draw(void) {
  Board *b = me(); int disc = 1; float in = ease_apply(EASE_OUT, timer_x(&b->in));
  pull_tick(&b->v); ph_drag(0, 0, SB_W, SB_H - INS_B - BAR_H, &b->v, 1); scroll_tick(&b->v); /* (never pulled down past its top: nothing is there) */
  /* Home: the cover of one title across the top (under the status bar), its logo, its genres, Play and My List on it;
     Discover: its rows from the top. No wordmark: the page is the content. */
  float y = -b->v.pos; if (disc) gfx_rect(0, 0, SB_W, SB_H, disc_page()); /* the page in the shown title's colour */
  ctx_row(ctx_act);
  ctx_add(T("Series"), b->filter == 1); ctx_add(T("Movies"), b->filter == 2); ctx_add("Animes", b->filter == 3); ctx_slide(filter_set, 3); bc_tick(); if (b->filter == 3) an_fill(); ctx_scrolled(b->v.pos);
  const Item *hi = disc ? NULL : hero_item(b);
  if (!disc) {
    float hh = SB_W * 0.86f + INS_T; char buf[600];
    const cJSON *hm = hi ? sb_meta_cached(hi->type, hi->id) : NULL; Item full; if (hm) { sb_fill_item(&full, hm, hi->type); if (!full.poster[0]) snprintf(full.poster, sizeof full.poster, "%s", hi->poster); } else if (hi) full = *hi;
    const char *bg = hi ? sb_bg_mid(&full, buf, sizeof buf) : NULL; GLuint t = bg && *bg ? img_get_shaped(bg, (int)SB_W, (int)hh, 0, 1) : 0;
    float py = y < 0 ? y * 0.5f : y; /* the cover moves at half the speed */
    /* as the page goes up, the cover dims, darkens at its edges and draws back a little; it fades in when it arrives */
    float gone = clampf(b->v.pos / (hh * 0.8f), 0, 1); static GLuint lastT; static Tween heroIn; if (t && t != lastT) { lastT = t; tween_set(&heroIn, 0); tween_to(&heroIn, 1, 0.6f, EASE_OUT); } tween_tick(&heroIn, phDt);
    float zs = 1.06f - 0.06f * ease_apply(EASE_OUT, heroIn.v) + 0.05f * gone; gfx_scale_push(zs, zs, SB_W / 2, py + hh * 0.45f);
    if (!t || !ph_picture(t, 0, py, SB_W, hh, 0, WHITE_A((int)(255 * heroIn.v * (1 - 0.85f * gone))))) ph_box(0, py, SB_W, hh, 0);
    gfx_scale_pop();
    if (gone > 0) { uint32_t pg = PAGE | 0xff000000u; float e = SB_W * 0.35f; /* the vignette closes in from the sides as it goes */
      gfx_rrect_h(0, py, e, hh, 0, col_alpha(pg, 0.9f * gone), col_alpha(pg, 0)); gfx_rrect_h(SB_W - e, py, e, hh, 0, col_alpha(pg, 0), col_alpha(pg, 0.9f * gone)); gfx_rect(0, py, SB_W, hh, col_alpha(pg, 0.45f * gone)); }
    if (hi) hit_add(0, y, SB_W, hh - 150, focus, NULL, -3, 0);
    gfx_rrect_v(0, py, SB_W, INS_T + 90, 0, BLACK_A(110), BLACK_A(0));
    gfx_rrect_v(0, y + hh * 0.38f, SB_W, hh * 0.62f + 2, 0, col_alpha(PAGE | 0xff000000u, 0), PAGE | 0xff000000u);
    float ly = y + hh - 250; char lb[600]; const char *logo = hi ? sb_logo_of(&full, lb, sizeof lb) : NULL; float lw = SB_W * 0.62f, lh = 120, asp = 0;
    GLuint lt = logo && *logo ? img_get(logo, (int)lw, (int)lh, &asp) : 0;
    if (lt && asp > 0) { float w = lw, h = w / asp; if (h > lh) { h = lh; w = h * asp; } gfx_image(lt, SB_W / 2 - w / 2, ly + lh - h, w, h, 0, WHITE_A(255), 0, 0, 1, 1); }
    else if (hi) text_draw_wrapped(hi->name, SB_W / 2, ly + 20, SB_W - 2 * PAD, 2, F_H1, 800, TXT, -0.6f, ALIGN_CENTER, 54);
    if (hi) { char g[200] = ""; const cJSON *gg; int k = 0; cJSON_ArrayForEach(gg, js_arr(hm, "genres")) if (cJSON_IsString(gg) && k < 3) { size_t l = strlen(g); snprintf(g + l, sizeof g - l, "%s%s", k ? "  \xc2\xb7  " : "", gg->valuestring); k++; }
      if (g[0]) text_draw(g, SB_W / 2, ly + lh + 12, F_SMALL, 600, WHITE_A(200), 0.2f, SB_W - 2 * PAD, ALIGN_CENTER); }
    float by = y + hh - 88, bw = (SB_W - 2 * PAD - 16) / 2;
    button(PAD, by, bw, 76, "play", T("Play"), 2, hero_act, 1, 0); button(PAD + bw + 16, by, bw, 76, hi && lib_has(hi->id) ? "ph_lib" : "ph_plus", T("My List"), 0, hero_act, 2, 0);
    y += hh + 30; }
  else { int ready = 0, total = 0; for (int i = 0; i < b->n; i++) { total++; ready += b->rows[i].got; }
    { static int fWas; if (fWas != b->filter) { fWas = b->filter; feat_switch(); } } /* (another choice: the spotlight's titles taken again, of that kind) */
    if (!F.n && (b->filter == 3 ? an_ready() : ready >= 2 || (total && ready == total))) feat_from_rows(b); feat_late(b); y += feat_draw(y) + 24; } /* the spotlight across the top, from the first rows that came */
  float sk = b->sw.on ? ease_apply(EASE_OUT, timer_x(&b->sw)) : 1; gfx_opacity_push((0.3f + 0.7f * in) * (0.2f + 0.8f * sk)); gfx_offset_push(110 * b->swDir * (1 - sk), 0);
  if (b->ordKey != lay_key()) home_order(b); /* (the order changed: Settings, another device, a switch of profile) */
  int waiting = 0, anDrawn = b->filter != 3, dayDrawn = 0;
  for (int oi = 0; oi <= b->nord; oi++) { int o = oi < b->nord ? b->ord[oi] : -5; if (!dayDrawn && o != -2 && o != -6) { dayDrawn = 1; y = day_rows(b, y); } if (oi == b->nord && anDrawn) break; /* (its rows hidden from Home's order: Animes still has them, last) */
    if (o == -2) { /* Continue Watching, always: with Series or Films picked, only that kind */
      static int fKey = -1, fN = -1; static const Item *fP; static double fAt;
      if (fKey != b->filter || (b->filter == 3 && app_now() - fAt > 1.5) || fN != b->cw.n || fP != b->cw.items) { fKey = b->filter; fN = b->cw.n; fP = b->cw.items; fAt = app_now(); itemlist_clear(&cwF); cwF.items = calloc(b->cw.n ? b->cw.n : 1, sizeof(Item)); cwF.n = 0;
        for (int i = 0; i < b->cw.n; i++) if (kind_item(b->filter, &b->cw.items[i])) cwF.items[cwF.n++] = b->cw.items[i]; }
      { static float cwK = -1; if (cwF.n > 0) b->lastY[0] = y + b->v.pos; y += row_draw_k(T("Continue Watching"), b->filter ? &cwF : &b->cw, 1, y, &b->cws, b->filter ? -12 : -2, focus, b->fr == (b->filter ? -12 : -2) ? b->fi : -1, &cwK); }
      { static float ltK = -1; static Scroll ltS; ItemList *lt = own_row(2); if (!b->filter) y += row_draw_k("Ver depois", lt, 0, y, &ltS, -10, focus, b->fr == -10 ? b->fi : -1, &ltK); } continue; }
    if (o == -6) continue; /* (For you: out of Home, its picks are in the spotlight) */
    if (o == -5 && b->filter == 3) { if (anDrawn) continue; anDrawn = 1; static float k[NAN_]; static Scroll s[NAN_]; static int ks; if (!ks) { ks = 1; for (int i = 0; i < NAN_; i++) k[i] = -1; } int got = 0;
      for (int i = 0; i < NAN_; i++) { got += anr[i].n; if (i == 1) continue; /* (today: with the rows of the day) */ if (i == 3 && anr[i].n) title_btn("Temporadas", y + 2, sea_btn); y += row_draw_k(an_title(i), &anr[i], i < 3 || anime_wide(i - 3), y, &s[i], -20 - i, focus, b->fr == -20 - i ? b->fi : -1, &k[i]); } if (!got) waiting++; continue; }
    if (o == -5) {
      static float anK = -1; static Scroll anS; ItemList *al = anime_row(); if (b->filter != 2 && al->n) title_btn("Temporadas", y + 2, sea_btn); if (b->filter != 2 && al->n) y += row_draw_k(T("Popular anime"), al, 0, y, &anS, -5, focus, b->fr == -5 ? b->fi : -1, &anK);
      { static float awK = -1; static Scroll awS; ItemList *aw = anime_row_k(1); if (b->filter != 2 && aw->n) y += row_draw_k(T("New episodes this week"), aw, 1, y, &awS, -7, focus, b->fr == -7 ? b->fi : -1, &awK); } continue; } /* (and the week's episodes, their day on the card) */ /* Lumen celular: Animes in Live TV's place (no TV on the phone) */
    if (o == -4 && b->filter == 3) { static float uaK = -1; static double at; if (app_now() - at > 1.5) { at = app_now(); itemlist_clear(&upF); upF.items = calloc((size_t)b->up.n + 1, sizeof(Item)); upF.n = 0; if (upF.items) for (int i = 0; i < b->up.n; i++) if (an_is(&b->up.items[i])) upF.items[upF.n++] = b->up.items[i]; }
      y += row_draw_k(T("Upcoming episodes"), &upF, 1, y, &b->ups, -11, focus, b->fr == -11 ? b->fi : -1, &uaK); continue; }
    if (o == -4) { static float upK = -1; if (b->filter != 2) y += row_draw_k(T("Upcoming episodes"), &b->up, 1, y, &b->ups, -4, focus, b->fr == -4 ? b->fi : -1, &upK); continue; } /* the library's series airing in the next two weeks */
    if (o < 0 || o >= b->n) continue; int i = o; HRow *r = &b->rows[i]; b->lastY[i + 2] = y + b->v.pos - INS_T - 20;
    if (!kind_row(b->filter, &r->def)) continue;
    if (!r->got) { waiting++; continue; }
    char t[200]; snprintf(t, sizeof t, "%s", T(r->def.title)); y += row_draw(t, &r->list, 0, y, &r->s, i, focus, b->fr == i ? b->fi : -1); row_more(b, i); }
  gfx_offset_pop();
  if (waiting) for (int k = 0; k < 2 && y < SB_H; k++) { ph_text(PAD, y + 10, 260, 1, F_H2 - 2, 40, ALIGN_START); for (int c = 0; c < 4; c++) ph_box(PAD + c * (POSTER_W + 14), y + 52, POSTER_W, POSTER_H, 14); y += 52 + POSTER_H + 36; }
  gfx_opacity_pop();
  b->v.max = y + b->v.pos - (SB_H - INS_B - BAR_H - ctx_room()) + 24;
  if (gotoCat >= 0 && app_now() - gotoAt > 0.35) { if (gotoCat < b->n && b->lastY[gotoCat + 2] > 0) scroll_to(&b->v, b->lastY[gotoCat + 2]); gotoCat = -1; }
  pull_draw(b->v.pos);
  /* who is watching: their face at the top right, on the picture (it scrolls with it); a tap: Who's watching */
  if (0 && SCR == SCR_HOME && profiles_on()) { /* (now on the bar's profile button) */ const Profile *p = profiles_get(profiles_active()); float d = 64, cx = SB_W - PAD - d / 2, cy = -b->v.pos + INS_T + 52, pk = press_k(cx - d / 2 - 12, cy - d / 2 - 12, d + 24, d + 24), sc = 1 - 0.08f * pk;
    if (p && cy > -d) { gfx_scale_push(sc, sc, cx, cy); gfx_shadow(cx - d / 2, cy - d / 2 + 4, d, d, d / 2, 18, BLACK_A(110)); face_draw(p->seed, p->pal, cx, cy, d, NULL, 1); gfx_ring(cx - d / 2, cy - d / 2, d, d, d / 2, 2, WHITE_A(70)); gfx_scale_pop();
      hit_act(cx - d / 2 - 12, cy - d / 2 - 12, d + 24, d + 24, face_act, 0, 0); } }
  /* the top: a shade under the status bar once the page has moved; Discover's name */
  float hk = b->v.pos > 120 ? 1 : b->v.pos / 120; hk = hk * hk * (3 - 2 * hk); gfx_rrect_v(0, 0, SB_W, INS_T + 30, 0, BLACK_A((int)(60 * hk)), BLACK_A(0)); /* (no blur on top: nothing there needs glass; a faint shade behind the clock) */
}
static int key(int k) { Board *b = me();
  if (k == K_OK) { const Item *it = focused_item(); if (it) { if (b->fr == -6) { extern void ph_foryou_opened(int); ph_foryou_opened(b->fi); } app_open_item(it); } return 1; }
  if (k == K_CH_UP) { scroll_top(&b->v); return 1; }
  if (k == K_BACK) { if (b->v.pos > 20) { scroll_top(&b->v); return 1; } return 0; }
  return 0;
}
static const Item *focused(void) { return focused_item(); }
static int origin(float *x, float *y) { *x = SB_W / 2; *y = SB_H / 2; return 0; }
Screen phHome = { enter, leave, key, tick, draw, focused, NULL, NULL, origin };
/* the TV's boards' hooks the core calls when the library changed */
void board_invalidate(void) { B[0].lib = B[1].lib = ~0u; }
/* the row a card is in (live TV: the channels beside the one played, for the next and the previous) */
int board_row_items(const char *id, const Item **items) { Board *b = me(); *items = NULL;
  { const Item *bi; int n = ph_live_band(&bi); for (int i = 0; i < n; i++) if (!strcmp(bi[i].id, id)) { *items = bi; return n; } } /* a channel of the Live TV row: that row is its line-up */
  for (int r = 0; r < b->n; r++) for (int i = 0; i < b->rows[r].list.n; i++) if (!strcmp(b->rows[r].list.items[i].id, id)) { *items = b->rows[r].list.items; return b->rows[r].list.n; }
  return 0; }
void board_rebuild(void) { lib_rows(me()); }
void board_refresh_quiet(void) { /* (the addons on changed, a profile switched or one turned off: the catalog rows made again, as the TV's board_addons_changed) */
  if (adSig && sb_addons_sig() != adSig) { for (int d = 0; d < 2; d++) if (B[d].n) load(&B[d], d); fprintf(stderr, "[home] the addons on changed: rows made again\n"); return; } board_rebuild(); }
void board_from_bar(void) {}
void lib_from_bar(void) {}
void tabs_warm_tick(void) {}
/* the splash waits for Home's first rows; the screensaver and the background trailer ask the boards */
int board_home_ready(void) { Board *b = &B[0]; for (int i = 0; i < b->n; i++) if (b->rows[i].got) return 1; return b->n == 0; }
int board_spot_up(void) { return 0; }
int board_saver_items(Item *out, int max) { Board *b = &B[0]; int n = 0; for (int i = 0; i < b->n && n < max; i++) for (int k = 0; k < b->rows[i].list.n && n < max && k < 8; k++) out[n++] = b->rows[i].list.items[k]; return n; }
/* titles from Home's first poster rows (Discover's when Home has none) and the first row's name: the guide's and
   Settings' pictures */
int board_sample(Item *out, int max, char *rowTitle, int cap) { for (int d = 0; d < 2; d++) { Board *b = &B[d]; for (int i = 0; i < b->n; i++) if (b->rows[i].list.n > 0) {
      int n = 0; for (int k = 0; k < b->rows[i].list.n && n < max; k++) out[n++] = b->rows[i].list.items[k]; if (rowTitle && cap > 0) snprintf(rowTitle, cap, "%s", T(b->rows[i].def.title)); return n; } } return 0; }
/* rows from addresses starting so (Trakt's watchlist changed elsewhere: "trakt:w/") asked again, in place, as the TV's */
void board_reask_url_prefix(const char *pfx) { size_t n = strlen(pfx); for (int k = 0; k < 2; k++) { Board *bb = &B[k]; for (int i = 0; i < bb->n; i++) if (!strncmp(bb->rows[i].def.url, pfx, n)) { bb->rows[i].retryAt = 0; sb_catalog(&bb->rows[i].def, got_row, (void *)(uintptr_t)((k << 24) | (i << 8) | (bb->gen & 255))); } } }

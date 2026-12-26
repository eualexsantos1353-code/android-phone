#include "core/calx.h"
#include "core/anix.h"
#include "core/toprows.h"
#include "core/organize.h"
#include "core/store.h"
#include "core/json.h"
#include "core/app.h"
#include "screens/player.h"
#include "platform/plat.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define BACK (40 * 86400.0)
#define AHEAD (90 * 86400.0)
#define NSCAN 140
typedef struct { char id[24], type[16]; int st, anime, n; double askedAt; Item it; struct { double at; int timed; short s, e; } v[24]; } Scan; /* st 0 to ask, 1 asked, 2 in */
static Scan *sc; static int nsc; static unsigned scLib, gen = 1; static double scAt, builtAt; static int dirty = 1, askN;
static CalEv *ev; static int nev; static unsigned anGen;
unsigned calx_gen(void) { return gen; }

static double day0(double t) { time_t x = (time_t)t; struct tm m; localtime_r(&x, &m); m.tm_hour = m.tm_min = m.tm_sec = 0; m.tm_isdst = -1; return (double)mktime(&m); }
/* an addon's date as this phone's day: midnight UTC says only the day, any other moment is where it falls here */
static double when(const char *r) { struct tm t; memset(&t, 0, sizeof t); int n = sscanf(r, "%d-%d-%dT%d:%d", &t.tm_year, &t.tm_mon, &t.tm_mday, &t.tm_hour, &t.tm_min); if (n < 3 || t.tm_year < 1900) return 0; t.tm_year -= 1900; t.tm_mon--;
  if (n < 5 || (!t.tm_hour && !t.tm_min)) { t.tm_hour = 12; t.tm_min = 0; t.tm_isdst = -1; return (double)mktime(&t); } return day0((double)timegm(&t)) + 43200; } /* (the hour an addon gives for a series is the network's guess: the day alone is kept) */
static void fill(Scan *s, const cJSON *m) {
  s->st = 2; s->n = 0; double now = (double)time(NULL); s->anime = sfilter_is_anime(s->type, s->id); char id[SB_ID]; snprintf(id, sizeof id, "%s", s->id);
  sb_fill_item(&s->it, m, s->type); snprintf(s->it.id, sizeof s->it.id, "%s", id); snprintf(s->it.type, sizeof s->it.type, "%s", s->type);
  if (!strcmp(s->type, "movie")) { double at = when(js_str(m, "released", "")); if (at > now - BACK && at < now + AHEAD) { s->v[0].at = at; s->v[0].s = s->v[0].e = 0; s->n = 1; } }
  else { const cJSON *v; cJSON_ArrayForEach(v, js_arr(m, "videos")) { int se = (int)js_num(v, "season", 0); if (se < 1) continue; double at = when(js_str(v, "released", js_str(v, "firstAired", ""))); if (at < now - BACK || at > now + AHEAD) continue;
      int k = s->n; if (k == 24) { memmove(&s->v[0], &s->v[1], sizeof s->v[0] * 23); k = 23; } else s->n++; /* (the last ones kept: a daily show would fill it with the past) */
      s->v[k].at = at; s->v[k].timed = 0; s->v[k].s = (short)se; s->v[k].e = (short)js_num(v, "episode", js_num(v, "number", 0)); } }
  dirty = 1; }
static void on_meta(cJSON *m, void *ud) { char *id = ud; if (askN > 0) askN--; for (int i = 0; m && i < nsc; i++) if (!strcmp(sc[i].id, id)) fill(&sc[i], m); } /* (a few bytes, once a title: the answer may come twice) */
typedef struct { const cJSON *l; const char *t; } LT; static int lt_cmp(const void *a, const void *b) { return strcmp(((const LT *)b)->t, ((const LT *)a)->t); }
static void scan(void) {
  scLib = lib_version(); scAt = app_now(); const cJSON *all = lib_all(), *l; int n = all ? cJSON_GetArraySize(all) : 0; if (n <= 0) return; LT *q = calloc((size_t)n, sizeof *q); if (!q) return; int k = 0;
  cJSON_ArrayForEach(l, all) { const char *id = js_str(l, "_id", l->string ? l->string : ""), *ty = js_str(l, "type", ""); int film = !strcmp(ty, "movie"); if ((!film && strcmp(ty, "series")) || strncmp(id, "tt", 2) || strlen(id) > 20) continue;
    if (js_bool(l, "removed", 0) && !js_bool(l, "temp", 0)) continue; if (film && lib_movie_watched(l)) continue; const cJSON *st = js_obj(l, "state"); const char *lw = js_str(st, "lastWatched", ""), *mt = js_str(l, "_mtime", "");
    q[k].l = l; q[k++].t = *lw && strncmp(lw, "1970", 4) && strcmp(lw, mt) > 0 ? lw : mt; }
  qsort(q, (size_t)k, sizeof *q, lt_cmp); if (k > NSCAN) k = NSCAN; Scan *ns = calloc((size_t)k + 1, sizeof *ns); if (!ns) { free(q); return; }
  for (int i = 0; i < k; i++) { snprintf(ns[i].id, sizeof ns[i].id, "%.23s", js_str(q[i].l, "_id", q[i].l->string ? q[i].l->string : "")); snprintf(ns[i].type, sizeof ns[i].type, "%s", js_str(q[i].l, "type", "series")); for (int j = 0; j < nsc; j++) if (!strcmp(sc[j].id, ns[i].id)) { ns[i] = sc[j]; break; } }
  free(sc); sc = ns; nsc = k; free(q); dirty = 1; }

/* ---- the list ---- */
static int ev_cmp(const void *a, const void *b) { const CalEv *x = a, *y = b; return x->at < y->at ? -1 : x->at > y->at ? 1 : y->mine - x->mine; }
static void add(CalEv **v, int *n, int *cap, const CalEv *e) { double d = day0(e->at); for (int i = 0; i < *n; i++) { CalEv *o = &(*v)[i]; if (strcmp(o->it.id, e->it.id) || day0(o->at) != d) continue; o->mine |= e->mine; if (o->e != e->e && !o->timed && e->s) { if (e->e < o->e) { o->e = e->e; o->s = e->s; } } else if (!o->s && e->s) { o->s = e->s; if (!o->e) o->e = e->e; } return; } /* (a title once a day: several episodes at once count as the first) */
  if (*n == *cap) { int c = *cap ? *cap * 2 : 128; CalEv *g = realloc(*v, (size_t)c * sizeof *g); if (!g) return; *v = g; *cap = c; } (*v)[(*n)++] = *e; }
static void push_alerts(void);
static void build(void) {
  CalEv *v = NULL; int n = 0, cap = 0; const AniAir *w; int nw = anix_week(&w);
  for (int i = 0; i < nw; i++) { CalEv e; memset(&e, 0, sizeof e); e.it = w[i].it; e.at = w[i].at; e.timed = 1; e.e = w[i].ep; e.mine = anix_follow(w[i].it.id); add(&v, &n, &cap, &e); }
  for (int i = 0; i < nsc; i++) if (sc[i].st == 2) for (int k = 0; k < sc[i].n; k++) { CalEv e; memset(&e, 0, sizeof e); e.it = sc[i].it; e.at = sc[i].v[k].at; e.s = sc[i].v[k].s; e.e = sc[i].v[k].e; e.kind = !strcmp(sc[i].type, "movie") ? 2 : sc[i].anime ? 0 : 1; e.mine = 1; add(&v, &n, &cap, &e); }
  ItemList so; if (soon_items(&so) > 0) { for (int i = 0; i < so.n; i++) if (so.items[i].airAt > 0) { CalEv e; memset(&e, 0, sizeof e); e.it = so.items[i]; e.at = e.it.airAt; e.it.airAt = 0; e.kind = 2; e.mine = lib_has(e.it.id); add(&v, &n, &cap, &e); } itemlist_clear(&so); }
  if (n) qsort(v, (size_t)n, sizeof *v, ev_cmp); free(ev); ev = v; nev = n; builtAt = app_now(); gen++; push_alerts(); }
static int want; /* (asked for once: from then on it is kept) */
void calx_refresh(void) { for (int i = 0; i < nsc; i++) sc[i].st = 0; scAt = 0; dirty = 1; }
void calx_tick(void) {
  if (!want) { if (app_now() > 12 && sb_signed_in() && app_splash_done) want = 1; else return; } if (player_open()) return; /* (a moment after the start: the pages first) */
  if (!scAt || (lib_version() != scLib && app_now() - scAt > 3) || app_now() - scAt > 6 * 3600) { if (scAt && app_now() - scAt > 6 * 3600) for (int i = 0; i < nsc; i++) sc[i].st = 0; scan(); }
  static double at; if (askN < 4 && app_now() - at > 0.12) for (int i = 0; i < nsc; i++) { Scan *s = &sc[i]; if (s->st == 1 && app_now() - s->askedAt > 60 && s->askedAt > 0) { s->askedAt = -1; if (askN > 0) askN--; } if (s->st) continue; at = app_now(); s->st = 1; s->askedAt = app_now(); const cJSON *m = sb_meta_cached(s->type, s->id); if (m) { fill(s, m); break; } char *id = strdup(s->id); if (id) { askN++; sb_meta(s->type, s->id, on_meta, id); } break; } /* (four at a time) */
  if (anGen != anix_gen()) { anGen = anix_gen(); dirty = 1; } if (dirty && app_now() - builtAt > (nev ? 2.5 : 0.8)) { dirty = 0; build(); } else if (app_now() - builtAt > 900) build(); }
int calx_all(const CalEv **out) { want = 1; *out = ev; if (nev) return nev; int left = !scAt; for (int i = 0; i < nsc; i++) left |= sc[i].st != 2 && sc[i].askedAt >= 0; const AniAir *w; return left || anix_week(&w) == -1 ? -1 : 0; }
int calx_day(double d0, const CalEv **out, int max) { int k = 0; double d1 = day0(d0 + 93600); for (int pass = 0; pass < 2; pass++) for (int i = 0; i < nev && k < max; i++) if (ev[i].at >= d0 && ev[i].at < d1 && (ev[i].mine ? 0 : 1) == pass) out[k++] = &ev[i]; return k; }
int calx_next(CalEv *o) { double now = (double)time(NULL), t0 = day0(now); for (int i = 0; i < nev; i++) if (ev[i].mine && (ev[i].timed ? ev[i].at > now : ev[i].at > t0 + 86400)) { *o = ev[i]; return 1; } return 0; }
void calx_line(const CalEv *e, char *o, size_t cap) { static const char *const K[3] = { "Anime", "S\xc3\xa9rie", "Filme" }; if (e->kind == 2) snprintf(o, cap, "Filme \xc2\xb7 estreia"); else if (e->s && e->e) snprintf(o, cap, "%s \xc2\xb7 S%d E%d", K[e->kind], e->s, e->e); else if (e->e) snprintf(o, cap, "%s \xc2\xb7 Epis\xc3\xb3""dio %d", K[e->kind], e->e); else snprintf(o, cap, "%s", K[e->kind]); }
int calx_today(ItemList *out, int kind) { want = 1; memset(out, 0, sizeof *out); const CalEv *l[30]; double now = (double)time(NULL); int n = calx_day(day0(now), l, 30); if (!n) return 0; out->items = calloc((size_t)n, sizeof(Item)); if (!out->items) return 0;
  for (int i = 0; i < n; i++) { if (kind >= 0 && l[i]->kind != kind) continue; Item *it = &out->items[out->n++]; *it = l[i]->it; const CalEv *e = l[i]; char ep[16] = ""; if (e->e) snprintf(ep, sizeof ep, " \xc2\xb7 Ep %d", e->e);
    if (e->kind == 2) snprintf(it->tag, sizeof it->tag, "Estreia \xc2\xb7 Filme"); else if (!e->timed) snprintf(it->tag, sizeof it->tag, "Hoje%s", ep); else if (e->at <= now) snprintf(it->tag, sizeof it->tag, "J\xc3\xa1 saiu%s", ep); else { time_t t = (time_t)e->at; struct tm m; localtime_r(&t, &m); char h[16]; app_fmt_hm(m.tm_hour, m.tm_min, h, sizeof h); snprintf(it->tag, sizeof it->tag, "%s%s", h, ep); } }
  out->total = out->n; return out->n; }

/* ---- the bells ---- */
int calx_bell(const char *id) { return cJSON_GetObjectItemCaseSensitive(store_node("bells"), id) != NULL; }
int calx_bell_toggle(const Item *it) { const cJSON *o = store_node("bells"); cJSON *n = cJSON_IsObject(o) ? cJSON_Duplicate(o, 1) : cJSON_CreateObject(); int on = !cJSON_GetObjectItemCaseSensitive(n, it->id); if (on) cJSON_AddNumberToObject(n, it->id, 1); else cJSON_DeleteItemFromObjectCaseSensitive(n, it->id); store_set_node("bells", n); gen++; push_alerts(); return on; }
/* what the phone's side needs with the app closed: the bells' episodes and the widget's next ones, in a file of ours */
extern void pplat_alerts_sync(void);
static void one(cJSON *a, const CalEv *e, double at) { cJSON *o = cJSON_CreateObject(); char ln[80]; calx_line(e, ln, sizeof ln); cJSON_AddStringToObject(o, "id", e->it.id); cJSON_AddStringToObject(o, "type", e->it.type); cJSON_AddStringToObject(o, "name", e->it.name); cJSON_AddStringToObject(o, "line", ln); cJSON_AddNumberToObject(o, "at", at); cJSON_AddBoolToObject(o, "timed", e->timed); cJSON_AddBoolToObject(o, "film", e->kind == 2);
  cJSON_AddStringToObject(o, "art", e->it.background[0] ? e->it.background : e->it.poster); cJSON_AddStringToObject(o, "poster", e->it.poster); cJSON_AddItemToArray(a, o); }
static void push_alerts(void) {
  if (!sc && !nev) return; double now = (double)time(NULL), t0 = day0(now); cJSON *j = cJSON_CreateObject(), *al = cJSON_AddArrayToObject(j, "alerts"), *nx = cJSON_AddArrayToObject(j, "next"); int na = 0, nn = 0;
  for (int i = 0; i < nev; i++) { const CalEv *e = &ev[i]; if (e->at < t0) continue; if (na < 80 && calx_bell(e->it.id)) { one(al, e, e->at); na++; } if (nn < 14 && e->mine && (e->timed ? e->at > now : 1)) { one(nx, e, e->at); nn++; } }
  char *t = cJSON_PrintUnformatted(j); cJSON_Delete(j); if (!t) return; static char *was; if (was && !strcmp(was, t)) { free(t); return; }
  char p[1200], q[1200]; snprintf(p, sizeof p, "%s/alerts.json", plat_data_dir()); snprintf(q, sizeof q, "%s/alerts.tmp", plat_data_dir()); FILE *f = fopen(q, "wb"); if (f) { fwrite(t, 1, strlen(t), f); if (!fclose(f) && !rename(q, p)) pplat_alerts_sync(); }
  free(was); was = t; fprintf(stderr, "[calx] %d titles read, %d dates; %d alerts, %d for the widget\n", nsc, nev, na, nn); }

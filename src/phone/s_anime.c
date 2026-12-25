/* Lumen: the Anime page on the phone (core/anix.c, the TV's own data): Home's "Animes" choice opens it. Three parts,
   picked in the row over the bar: Início (behind, today, continuations, then TMDB's rows), Calendário (the week, a day at a
   time) and Temporadas (a season, a genre, the posters). And the order to watch, a sheet from a title's page. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "phone/phone.h"
#include "core/anix.h"
#include "core/anime.h"
#include "core/keys.h"
#include "core/i18n.h"
#include "core/json.h"
#include "ui/text.h"
#include "ui/img.h"
#include "ui/icon.h"
#include "ui/widgets.h"
extern const char *detail_id(void);
#define NR (3 + ANIME_ROWS)
static struct { int page, day, si, gi, fr, fi, dir; ItemList row[NR]; Scroll rs[NR], v[3], seaS, genS; double at; unsigned gen; int seenDay; Tween in; } A = { .day = -1, .si = 1, .fr = -1 };
static const char *const RT[3] = { "Voc\xc3\xaa est\xc3\xa1 atrasado", "Hoje", "Continua\xc3\xa7\xc3\xb5""es que voc\xc3\xaa perdeu" };
static void rows_fill(void) { A.at = app_now(); A.gen = anix_gen(); for (int i = 0; i < NR; i++) { ItemList l; int n = i == 0 ? anix_behind(&l) : i == 1 ? anix_today(&l) : i == 2 ? anix_sequels(&l) : anime_items(i - 3, &l); if (n > 0 || i < 3) { itemlist_clear(&A.row[i]); if (n > 0) A.row[i] = l; } } }
static int today_ix(void) { time_t t = time(NULL); struct tm m; localtime_r(&t, &m); return (m.tm_wday + 6) % 7; }
static int day_list(int d, const AniAir **out, int max) { const AniAir *w; int n = anix_week(&w), k = 0; double mon = anix_monday(); time_t dt = (time_t)(mon + d * 86400.0 + 43200); struct tm a; localtime_r(&dt, &a);
  for (int pass = 0; pass < 2; pass++) for (int i = 0; i < n && k < max; i++) { time_t at = (time_t)w[i].at; struct tm b; localtime_r(&at, &b); if (b.tm_yday == a.tm_yday && (anix_follow(w[i].it.id) ? 0 : 1) == pass) out[k++] = &w[i]; } return k; } /* (the followed first, each by its hour) */
static void season_at(int i, int *y, int *q) { time_t t = time(NULL); struct tm m; localtime_r(&t, &m); int a = (m.tm_year + 1900) * 4 + m.tm_mon / 3 + 1 - i; *y = a / 4; *q = a % 4; } /* 0 the next one, 1 the one on air, then back */
static int sea_items(const ItemList **l) { int y, q; season_at(A.si, &y, &q); return anix_season(y, q, A.gi, l); }
static const Item *focused_(void) { if (A.fr >= 0 && A.fr < NR) return A.fi < A.row[A.fr].n ? &A.row[A.fr].items[A.fi] : NULL;
  if (A.fr == 100) { const AniAir *l[64]; int n = day_list(A.day, l, 64); return A.fi < n ? &l[A.fi]->it : NULL; }
  if (A.fr == 101) { const ItemList *l; int n = sea_items(&l); return A.fi < n ? &l->items[A.fi] : NULL; } return NULL; }
static void focus(int r, int i) { A.fr = r; A.fi = i; const Item *it = focused_(); if (it) { accent_tint_fetch(it->id, it->poster, it->logo); ph_logo_ahead(it); } }
static void page_act(int i, int b) { (void)b; if (i == A.page || i < 0 || i > 2) return; A.dir = i > A.page ? 1 : -1; A.page = i; A.fr = -1; tween_set(&A.in, 0); tween_to(&A.in, 1, 0.3f, EASE_OUT); }
static void day_act(int d, int b) { (void)b; if (d == A.day) return; A.day = d; A.v[1].pos = 0; A.v[1].vel = 0; A.fr = -1; pplat_haptic_k(HK_PICK, 0.5f); }
static void sea_act(int i, int b) { (void)b; A.si = i; A.v[2].pos = 0; A.v[2].vel = 0; A.fr = -1; }
static void gen_act(int i, int b) { (void)b; A.gi = i; A.v[2].pos = 0; A.v[2].vel = 0; A.fr = -1; }
static void centre(const char *t, float y) { text_draw_wrapped(t, SB_W / 2, y, SB_W - 2 * PAD - 40, 4, F_BODY, 500, TXT2, 0, ALIGN_CENTER, 36); }
static void picture(const char *u, const char *alt, float x, float y, float w, float h, float r) { const char *s = u && *u ? u : alt; GLuint t = s && *s ? img_get_shaped(s, (int)w, (int)h, r, 1) : 0; if (!t || !ph_picture(t, x, y, w, h, r, WHITE_A(255))) ph_box(x, y, w, h, r); }
static void home_draw(float top) { float y = top - A.v[0].pos; int any = 0; static float k[NR]; static int ks; if (!ks) { ks = 1; for (int i = 0; i < NR; i++) k[i] = -1; }
  for (int i = 0; i < NR; i++) { if (A.row[i].n) any = 1; y += row_draw_k(i < 3 ? RT[i] : T(anime_title(i - 3)), &A.row[i], i < 3 || anime_wide(i - 3), y, &A.rs[i], i, focus, A.fr == i ? A.fi : -1, &k[i]); }
  if (!any) for (int q = 0; q < 2; q++) { ph_text(PAD, y + 10, 260, 1, F_H2 - 2, 40, ALIGN_START); for (int c = 0; c < 4; c++) ph_box(PAD + c * (POSTER_W + 14), y + 52, POSTER_W, POSTER_H, 14); y += 52 + POSTER_H + 36; }
  A.v[0].max = y + A.v[0].pos - (SB_H - INS_B - BAR_H - ctx_room()) + 24; }
static void cal_days(float top, int td, double mon, float cw, float gap, float ch) {
  static const char *const D[7] = { "Seg", "Ter", "Qua", "Qui", "Sex", "S\xc3\xa1""b", "Dom" };
  for (int d = 0; d < 7; d++) { float x = PAD + d * (cw + gap); int on = d == A.day; float pk = press_k(x, top, cw, ch); time_t dt = (time_t)(mon + d * 86400.0 + 43200); struct tm t; localtime_r(&dt, &t); char n[8]; snprintf(n, sizeof n, "%02d", t.tm_mday);
    gfx_rrect(x, top, cw, ch, 22, on ? WHITE_A(242) : WHITE_A((int)(14 + 20 * pk))); if (d == td && !on) gfx_ring(x, top, cw, ch, 22, 2, ACC2 | 0xff000000u);
    text_draw(D[d], x + cw / 2, top + 14, F_SMALL, 700, on ? RGB(14, 12, 20) : d == td ? ACC3 : TXT2, 0, 0, ALIGN_CENTER); text_draw(n, x + cw / 2, top + 44, F_H2 - 2, 800, on ? RGB(14, 12, 20) : TXT, 0, 0, ALIGN_CENTER); hit_act(x, top, cw, ch, day_act, d, 0); }
}
static void cal_list(float lt, int st, int td, double now);
static void cal_draw(float top) {
  const AniAir *w; int st = anix_week(&w), td = today_ix(); if (A.day < 0 || A.seenDay != td) { A.day = td; A.seenDay = td; } double now = (double)time(NULL), mon = anix_monday();
  float gap = 8, cw = (SB_W - 2 * PAD - 6 * gap) / 7, ch = 96;
  cal_list(top + ch + 20, st, td, now); cal_days(top, td, mon, cw, gap, ch); }
static void cal_list(float lt, int st, int td, double now) {
  if (st <= 0) { if (st < 0) spinner(SB_W / 2, lt + 90, 18); else centre("O calend\xc3\xa1rio n\xc3\xa3o respondeu agora. Tentando de novo em instantes.", lt + 60); return; }
  const AniAir *l[64]; int n = day_list(A.day, l, 64); if (!n) { centre("Nenhum anime nesse dia.", lt + 60); return; }
  Scroll *s = &A.v[1]; float bot = SB_H - INS_B - BAR_H - ctx_room(), rh = 146; ph_drag(0, lt, SB_W, SB_H - lt, s, 1); scroll_tick(s); gfx_clip_push(0, lt, SB_W, SB_H - lt); float y = lt - s->pos;
  for (int i = 0; i < n; i++, y += rh) { if (y > SB_H || y + rh < lt) continue; const AniAir *a = l[i]; int fol = anix_follow(a->it.id), old = a->at <= now; float pk = press_k(PAD, y, SB_W - 2 * PAD, rh - 14), iw = 206, ih = 116, tx = PAD + 8 + iw + 20, tw = SB_W - PAD - 16 - tx;
    if (old && !fol) gfx_opacity_push(0.6f); gfx_rrect(PAD, y, SB_W - 2 * PAD, rh - 14, 20, WHITE_A((int)(11 + 16 * pk))); if (fol) gfx_ring(PAD + 1, y + 1, SB_W - 2 * PAD - 2, rh - 16, 19, 2.5f, ACC2 | 0xff000000u);
    picture(a->it.background, a->it.poster, PAD + 8, y + 8, iw, ih, 14); time_t at = (time_t)a->at; struct tm m; localtime_r(&at, &m); char hm[16], ln[80]; app_fmt_hm(m.tm_hour, m.tm_min, hm, sizeof hm); text_draw(hm, tx, y + 14, F_BODY, 800, ACC3, 0, 0, ALIGN_START);
    int nl = text_draw_wrapped(a->it.name, tx, y + 46, tw, 2, F_SMALL + 1, 700, TXT, 0, ALIGN_START, 28); int left = (int)((a->at - now) / 60) + 1;
    if (old) snprintf(ln, sizeof ln, "Ep %d \xc2\xb7 j\xc3\xa1 saiu", a->ep); else if (A.day == td && left >= 60) snprintf(ln, sizeof ln, "Ep %d \xc2\xb7 falta %dh%02d", a->ep, left / 60, left % 60); else if (A.day == td) snprintf(ln, sizeof ln, "Ep %d \xc2\xb7 falta %d min", a->ep, left); else snprintf(ln, sizeof ln, "Epis\xc3\xb3""dio %d", a->ep);
    text_draw(ln, tx, y + 50 + nl * 28, F_TINY, 600, TXT3, 0, tw, ALIGN_START); if (old && !fol) gfx_opacity_pop(); hit_add(PAD, y, SB_W - 2 * PAD, rh - 14, focus, NULL, 100, i); }
  s->max = y + s->pos - bot + 20; if (s->max < 0) s->max = 0; gfx_clip_pop(); }
static float chips(float y, Scroll *s, int n, const char *(*nm)(int), int on, HitFn act) { ph_drag(0, y - 4, SB_W, 64, s, 0); scroll_tick(s); float x = PAD - s->pos, x0 = x; for (int i = 0; i < n; i++) x += chip(x, y, nm(i), i == on, act, i, 0) + 10; s->max = (x - x0) - 10 - (SB_W - 2 * PAD); if (s->max < 0) s->max = 0; return 56 + 14; }
static const char *sea_nm(int i) { static const char *const S[4] = { "Inverno", "Primavera", "Ver\xc3\xa3o", "Outono" }; static char b[6][40]; int y, q; season_at(i, &y, &q); snprintf(b[i], 40, "%s %d", S[q], y); return b[i]; }
static void sea_grid(float y) {
  const ItemList *l; int n = sea_items(&l); if (n <= 0) { if (n == -1) for (int i = 0; i < 6; i++) { float w = (SB_W - 2 * PAD - 28) / 3; ph_box(PAD + (i % 3) * (w + 14), y + (i / 3) * (w * 1.5f + 14), w, w * 1.5f, 14); } else centre(n == -2 ? "O AniList n\xc3\xa3o respondeu agora. Tentando de novo em instantes." : "Nenhum anime desse g\xc3\xaanero nessa temporada.", y + 60); return; }
  Scroll *s = &A.v[2]; ph_drag(0, y, SB_W, SB_H - y, s, 1); scroll_tick(s); gfx_clip_push(0, y, SB_W, SB_H - y); float h = poster_grid(l, y - s->pos, focus, 101, A.fr == 101 ? A.fi : -1); gfx_clip_pop(); s->max = h - (SB_H - INS_B - BAR_H - ctx_room() - y) + 20; if (s->max < 0) s->max = 0; }
static void sea_draw(float top) { sea_grid(top + 146); chips(top, &A.seaS, 6, sea_nm, A.si, sea_act); chips(top + 70, &A.genS, ANIX_GENRES, anix_genre_name, A.gi, gen_act); }
static void draw(void) {
  gfx_rect(0, 0, SB_W, SB_H, col_mix(PAGE | 0xff000000u, ACC | 0xff000000u, 0.10f)); if (A.page == 0) { ph_drag(0, 0, SB_W, SB_H - INS_B - BAR_H, &A.v[0], 1); scroll_tick(&A.v[0]); }
  float e = A.in.v, top = INS_T + 108; gfx_opacity_push(0.15f + 0.85f * e); gfx_offset_push(80 * A.dir * (1 - e), 0); if (A.page == 0) home_draw(top); else if (A.page == 1) cal_draw(top); else sea_draw(top); gfx_offset_pop(); gfx_opacity_pop();
  ctx_row(page_act); ctx_add("In\xc3\xad""cio", A.page == 0); ctx_add("Calend\xc3\xa1rio", A.page == 1); ctx_add("Temporadas", A.page == 2); ctx_slide(page_act, 3); ctx_pinned();
  top_bar("Animes", 1, A.page == 0 ? A.v[0].pos : 0); }
static void tick(float dt) { tween_tick(&A.in, dt); if (!A.at || app_now() - A.at > 60 || (A.gen != anix_gen() && app_now() - A.at > 0.6)) rows_fill(); else { static double q; if (app_now() - q > 2) { q = app_now(); for (int i = 3; i < NR; i++) if (!A.row[i].n) { ItemList l; if (anime_items(i - 3, &l) > 0) A.row[i] = l; } } } }
static void enter(const void *p) { (void)p; bg_clear(); if (A.in.v < 1) { A.dir = 0; tween_set(&A.in, 0); tween_to(&A.in, 1, 0.3f, EASE_OUT); } rows_fill(); }
static void leave(void) {}
static int key(int k) { if (k == K_OK) { const Item *it = focused_(); if (it) { Item c = *it; app_open_item(&c); } return 1; } if (k == K_CH_UP) { scroll_top(&A.v[A.page]); return 1; } if (k == K_BACK && A.page) { page_act(0, 0); return 1; } return 0; }
static int origin(float *x, float *y) { *x = SB_W / 2; *y = SB_H / 2; return 0; }
static void out(float k) { phone_out(draw, k); }
Screen phAnime = { enter, leave, key, tick, draw, focused_, NULL, NULL, origin, out };

/* ---- the order to watch ---- */
static struct { char im[16], name[256]; Scroll v; double at; signed char seen[40]; } O;
static int o_seen(const AniOrd *a) { if (!a->im[0]) return 0; const cJSON *l = lib_get(a->im); if (!l) return 0; if (a->film) return lib_movie_watched(l); const cJSON *m = sb_meta_cached("series", a->im), *vs = js_arr(m, "videos"), *v; if (!vs) return 0; static int fl[WATCH_MAX]; memset(fl, 0, sizeof fl); lib_ep_watched_map(l, vs, fl); int k = 0, n = 0, s = 0; cJSON_ArrayForEach(v, vs) { int se = (int)js_num(v, "season", 0); if (k < WATCH_MAX && se >= 1 && (!a->season || se == a->season)) { n++; s += fl[k] != 0; } k++; } return n && s >= n; }
static void o_act(int i, int b) { (void)b; const AniOrd *l; int n = anix_order(O.im, &l); if (i < 0 || i >= n) return; const AniOrd *a = &l[i]; if (!a->im[0]) { toast("Esse ainda n\xc3\xa3o tem p\xc3\xa1gina no Lumen", 2400, NULL); return; }
  DetailParams p; memset(&p, 0, sizeof p); snprintf(p.it.id, sizeof p.it.id, "%s", a->im); snprintf(p.it.type, sizeof p.it.type, "%s", a->film ? "movie" : "series"); snprintf(p.it.name, sizeof p.it.name, "%s", a->name); snprintf(p.it.poster, sizeof p.it.poster, "%s", a->cover); ph_sheet_close(); if (SCR == SCR_DETAIL && !strcmp(detail_id(), a->im)) return; app_go(SCR_DETAIL, &p, 0); }
static void o_draw(float a) { const AniOrd *l; int n = anix_order(O.im, &l); float rh = 172, h = 150 + (n > 0 ? n * rh : 200) + INS_B + 20, hm = SB_H - INS_T - 40; if (h > hm) h = hm; float y = sheet_panel(h, a), lt = y + 132, lb = y + h - INS_B - 10;
  text_draw("Ordem para assistir", PAD, y + 38, F_H2, 800, TXT, -0.3f, 0, ALIGN_START); text_draw("Por ordem de lan\xc3\xa7""amento", PAD, y + 82, F_SMALL, 500, TXT3, 0, 0, ALIGN_START);
  if (n <= 0) { if (n < 0) spinner(SB_W / 2, lt + 60, 18); else centre("N\xc3\xa3o achei a ordem desse anime agora.", lt + 40); return; }
  if (app_now() - O.at > 1.5) { O.at = app_now(); for (int i = 0; i < n && i < 40; i++) O.seen[i] = (signed char)o_seen(&l[i]); }
  O.v.max = n * rh - (lb - lt); if (O.v.max < 0) O.v.max = 0; ph_drag(0, lt, SB_W, lb - lt, &O.v, 1); scroll_tick(&O.v); gfx_clip_push(0, lt, SB_W, lb - lt); float ry = lt - O.v.pos;
  for (int i = 0; i < n; i++, ry += rh) { if (ry > lb || ry + rh < lt) continue; const AniOrd *o = &l[i]; int sn = i < 40 && O.seen[i], here = !strcmp(o->im, O.im); float pk = press_k(24, ry, SB_W - 48, rh - 10); if (pk > 0 || here) gfx_rrect(24, ry, SB_W - 48, rh - 10, 20, WHITE_A((int)((here ? 12 : 0) + 16 * pk)));
    if (!o->im[0]) gfx_opacity_push(0.5f); picture(o->cover, "", PAD + 60, ry + 6, 100, 150, 12); gfx_circle(PAD + 26, ry + 80, 22, sn ? RGB(0x36, 0xc2, 0x75) : WHITE_A(26)); if (sn) icon_draw("ph_check", PAD + 11, ry + 65, 30, RGB(4, 21, 11)); else { char b[8]; snprintf(b, sizeof b, "%d", i + 1); text_draw(b, PAD + 26, ry + 80 - text_line_height(F_SMALL) / 2.0f, F_SMALL, 800, TXT, 0, 0, ALIGN_CENTER); }
    float tx = PAD + 182; int nl = text_draw_wrapped(o->name, tx, ry + 24, SB_W - PAD - tx, 3, F_BODY, 700, TXT, 0, ALIGN_START, 33); text_draw(sn ? "Visto" : o->info, tx, ry + 32 + nl * 33, F_SMALL, 500, sn ? RGB(0x6f, 0xdd, 0x9e) : TXT3, 0, SB_W - PAD - tx, ALIGN_START); if (!o->im[0]) gfx_opacity_pop(); hit_act(24, ry < lt ? lt : ry, SB_W - 48, ry < lt ? rh - 10 - (lt - ry) : rh - 10, o_act, i, 0); }
  gfx_clip_pop(); }
static const PhSheet oSheet = { o_draw, NULL, NULL };
void ph_order_open(const char *im) { memset(&O, 0, sizeof O); snprintf(O.im, sizeof O.im, "%.15s", im); ph_sheet_open(&oSheet); }

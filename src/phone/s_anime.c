/* Lumen: two pages: the Calendar (core/calx.c: anime with their hour, the library's series and films by their day; a week
   at a time or the month, a bell on each title) and the Seasons (a season, a genre, the posters: core/anix.c). And the
   order to watch, a sheet from a title's page. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "phone/phone.h"
#include "core/anix.h"
#include "core/calx.h"
#include "core/store.h"
#include "core/keys.h"
#include "core/i18n.h"
#include "core/json.h"
#include "ui/text.h"
#include "ui/img.h"
#include "ui/icon.h"
#include "ui/widgets.h"
extern const char *detail_id(void);
static struct { int page, si, gi, fr, fi, month, moff; double sel, today; Scroll v[2], seaS, genS, dayS; Tween in; } A = { .si = 1, .fr = -1, .month = -1 };
static double day_at(double t, int add) { time_t x = (time_t)t; struct tm m; localtime_r(&x, &m); m.tm_hour = m.tm_min = m.tm_sec = 0; m.tm_mday += add; m.tm_isdst = -1; return (double)mktime(&m); }
static CalEv cl[64]; static int ncl; /* the chosen day's, as drawn */
static void season_at(int i, int *y, int *q) { time_t t = time(NULL); struct tm m; localtime_r(&t, &m); int a = (m.tm_year + 1900) * 4 + m.tm_mon / 3 + 1 - i; *y = a / 4; *q = a % 4; } /* 0 the next one, 1 the one on air, then back */
static int sea_items(const ItemList **l) { int y, q; season_at(A.si, &y, &q); return anix_season(y, q, A.gi, l); }
static const Item *focused_(void) { if (A.fr == 100) return A.fi < ncl ? &cl[A.fi].it : NULL;
  if (A.fr == 101) { const ItemList *l; int n = sea_items(&l); return A.fi < n ? &l->items[A.fi] : NULL; } return NULL; }
static void focus(int r, int i) { A.fr = r; A.fi = i; const Item *it = focused_(); if (it) { accent_tint_fetch(it->id, it->poster, it->logo); ph_logo_ahead(it); } }
static void mode_act(int i, int b) { (void)b; if (i == A.month || i < 0 || i > 1) return; A.month = i; A.moff = 0; A.v[0].pos = 0; store_set("calMonth", i ? "true" : "false"); }
static void day_act(int d, int b) { (void)b; double t = day_at(A.today, d); if (t == A.sel) return; A.sel = t; A.fr = -1; pplat_haptic_k(HK_PICK, 0.5f); }
static void mon_act(int d, int b) { (void)b; A.moff += d; pplat_haptic_k(HK_PICK, 0.4f); }
static void bell_act(int i, int b) { (void)b; if (i < 0 || i >= ncl) return; int on = calx_bell_toggle(&cl[i].it); pplat_haptic_k(HK_POP, 0.6f); static char t[200]; snprintf(t, sizeof t, on ? "Vou avisar quando sair: %.140s" : "Sem aviso: %.140s", cl[i].it.name); toast(t, 2200, NULL); if (on) { void pplat_ask_notifications(void); pplat_ask_notifications(); } }
static void next_act(int a, int b) { (void)a; (void)b; CalEv e; if (calx_next(&e)) app_open_item(&e.it); }
static void sea_act(int i, int b) { (void)b; A.si = i; A.v[1].pos = 0; A.v[1].vel = 0; A.fr = -1; }
static void gen_act(int i, int b) { (void)b; A.gi = i; A.v[1].pos = 0; A.v[1].vel = 0; A.fr = -1; }
static void centre(const char *t, float y) { text_draw_wrapped(t, SB_W / 2, y, SB_W - 2 * PAD - 40, 4, F_BODY, 500, TXT2, 0, ALIGN_CENTER, 36); }
static void picture(const char *u, const char *alt, float x, float y, float w, float h, float r) { const char *s = u && *u ? u : alt; GLuint t = s && *s ? img_get_shaped(s, (int)w, (int)h, r, 1) : 0; if (!t || !ph_picture(t, x, y, w, h, r, WHITE_A(255))) ph_box(x, y, w, h, r); }
static const uint32_t KC[3] = { 0xffb18cffu, 0xff5cb8ffu, 0xffffc04du }; /* an anime, a series, a film (by its dot) */
static const char *const WD[7] = { "Seg", "Ter", "Qua", "Qui", "Sex", "S\xc3\xa1""b", "Dom" };
static const char *const MN[12] = { "Janeiro", "Fevereiro", "Mar\xc3\xa7o", "Abril", "Maio", "Junho", "Julho", "Agosto", "Setembro", "Outubro", "Novembro", "Dezembro" };
static int day_kinds(double d, int *mine) { const CalEv *e[64]; int n = calx_day(d, e, 64), k = 0; *mine = 0; for (int i = 0; i < n; i++) { k |= 1 << e[i]->kind; *mine |= e[i]->mine; } return k; }
static void dots(float cx, float y, int k) { int n = (k & 1) + (k >> 1 & 1) + (k >> 2 & 1); float x = cx - (n - 1) * 7; for (int i = 0; i < 3; i++) if (k >> i & 1) { gfx_circle(x, y, 4.5f, KC[i]); x += 14; } }
static void left_txt(const CalEv *e, char *o, size_t c) { double now = (double)time(NULL); int days = (int)((day_at(e->at, 0) - day_at(now, 0)) / 86400 + 0.5); if (!e->timed || days > 1) { if (days < 1) snprintf(o, c, "hoje"); else if (days == 1) snprintf(o, c, "amanh\xc3\xa3"); else snprintf(o, c, "em %d dias", days); return; } int m = (int)((e->at - now) / 60) + 1; if (m >= 60) snprintf(o, c, "em %dh%02d", m / 60, m % 60); else snprintf(o, c, "em %d min", m); }
/* the next one of the person's own, counting down */
static float next_card(float y) { CalEv e; if (!calx_next(&e)) return 0; float w = SB_W - 2 * PAD, h = 176, pk = press_k(PAD, y, w, h), s = 1 - 0.02f * pk; gfx_scale_push(s, s, SB_W / 2, y + h / 2); picture(e.it.background, e.it.poster, PAD, y, w, h, 26); gfx_rrect(PAD, y, w, h, 26, BLACK_A(120)); gfx_rrect_v(PAD, y + h * 0.3f, w, h * 0.7f, 26, BLACK_A(0), BLACK_A(170));
  char lt[40], ln[80]; left_txt(&e, lt, sizeof lt); calx_line(&e, ln, sizeof ln); text_draw("O pr\xc3\xb3ximo seu", PAD + 24, y + 22, F_SMALL, 700, WHITE_A(200), 0, 0, ALIGN_LEFT); text_draw(e.it.name, PAD + 24, y + h - 92, F_H2 - 2, 800, WHITE_A(255), -0.3f, w - 48, ALIGN_LEFT); text_draw(ln, PAD + 24, y + h - 48, F_SMALL, 600, WHITE_A(210), 0, w - 220, ALIGN_LEFT);
  float tw = text_width(lt, F_BODY, 800, 0) + 36; gfx_rrect(PAD + w - 20 - tw, y + 18, tw, 48, 24, WHITE_A(242)); text_draw(lt, PAD + w - 20 - tw + 18, y + 18 + 24 - text_line_height(F_BODY) / 2.0f, F_BODY, 800, RGB(14, 12, 20), 0, 0, ALIGN_LEFT); gfx_scale_pop(); hit_act(PAD, y, w, h, next_act, 0, 0); return h + 24; }
static float week_strip(float y) { time_t t = (time_t)A.today; struct tm m; localtime_r(&t, &m); int back = (m.tm_wday + 6) % 7, n = 28; float gap = 8, cw = (SB_W - 2 * PAD - 6 * gap) / 7, ch = 112; ph_drag(0, y, SB_W, ch, &A.dayS, 0); scroll_tick(&A.dayS); A.dayS.max = (n - 7) * (cw + gap);
  for (int d = 0; d < n; d++) { float x = PAD + d * (cw + gap) - A.dayS.pos; if (x > SB_W || x + cw < 0) continue; double dd = day_at(A.today, d - back); int on = dd == A.sel, td = dd == A.today, mine, k = day_kinds(dd, &mine); time_t q = (time_t)dd; struct tm b; localtime_r(&q, &b); char c[8]; snprintf(c, sizeof c, "%02d", b.tm_mday); float pk = press_k(x, y, cw, ch);
    gfx_rrect(x, y, cw, ch, 22, on ? WHITE_A(242) : WHITE_A((int)(14 + 20 * pk))); if (td && !on) gfx_ring(x, y, cw, ch, 22, 2, ACC2 | 0xff000000u);
    text_draw(WD[(b.tm_wday + 6) % 7], x + cw / 2, y + 14, F_SMALL, 700, on ? RGB(14, 12, 20) : td ? ACC3 : TXT2, 0, 0, ALIGN_CENTER); text_draw(c, x + cw / 2, y + 42, F_H2 - 2, 800, on ? RGB(14, 12, 20) : TXT, 0, 0, ALIGN_CENTER); dots(x + cw / 2, y + 94, k); hit_act(x, y, cw, ch, day_act, d - back, 0); } return ch + 22; }
static float month_grid(float y) { time_t t = (time_t)A.today; struct tm m; localtime_r(&t, &m); m.tm_mon += A.moff; m.tm_mday = 1; m.tm_hour = m.tm_min = m.tm_sec = 0; m.tm_isdst = -1; double first = (double)mktime(&m); int lead = (m.tm_wday + 6) % 7, mon = m.tm_mon; char ti[40]; snprintf(ti, sizeof ti, "%s %d", MN[mon], m.tm_year + 1900);
  text_draw(ti, SB_W / 2, y + 28 - text_line_height(F_BODY + 2) / 2.0f, F_BODY + 2, 800, TXT, 0, 0, ALIGN_CENTER); for (int i = 0; i < 2; i++) { if (i ? A.moff >= 3 : A.moff <= -1) continue; float x = i ? SB_W - PAD - 56 : PAD; gfx_rrect(x, y, 56, 56, 28, WHITE_A((int)(16 + 24 * press_k(x, y, 56, 56)))); if (i) icon_draw("ph_chev", x + 12, y + 12, 32, WHITE_A(220)); else icon_draw_rot("ph_chev", x + 12, y + 12, 32, WHITE_A(220), 180); hit_act(x, y, 56, 56, mon_act, i ? 1 : -1, 0); }
  y += 70; float cw = (SB_W - 2 * PAD) / 7, ch = 74; for (int i = 0; i < 7; i++) text_draw(WD[i], PAD + (i + 0.5f) * cw, y, F_TINY, 700, TXT3, 0, 0, ALIGN_CENTER); y += 34; int row = 0;
  for (int i = 0; i < 31; i++) { double dd = day_at(first, i); time_t q = (time_t)dd; struct tm b; localtime_r(&q, &b); if (b.tm_mon != mon) break; int p = lead + i, on = dd == A.sel, td = dd == A.today, mine, k = day_kinds(dd, &mine); row = p / 7; float cx = PAD + (p % 7 + 0.5f) * cw, cy = y + row * ch; char c[8]; snprintf(c, sizeof c, "%d", b.tm_mday);
    if (on) gfx_circle(cx, cy + 25, 27, WHITE_A(242)); else if (td) gfx_ring(cx - 27, cy - 2, 54, 54, 27, 2, ACC2 | 0xff000000u); text_draw(c, cx, cy + 25 - text_line_height(F_BODY) / 2.0f, F_BODY, mine ? 800 : 600, on ? RGB(14, 12, 20) : k ? TXT : TXT3, 0, 0, ALIGN_CENTER); dots(cx, cy + 62, k); hit_act(cx - cw / 2, cy - 4, cw, ch, day_act, (int)((dd - A.today) / 86400 + (dd > A.today ? 0.5 : -0.5)), 0); }
  return 104 + (row + 1) * ch + 16; }
static void cal_draw(float top) { if (A.month < 0) A.month = store_bool("calMonth", 0); double td = day_at((double)time(NULL), 0); if (A.today != td) { A.today = td; A.sel = td; } double now = (double)time(NULL);
  const CalEv *all; int st = calx_all(&all); Scroll *s = &A.v[0]; ph_drag(0, top, SB_W, SB_H - top, s, 1); scroll_tick(s); gfx_clip_push(0, top, SB_W, SB_H - top); float y = top - s->pos; y += next_card(y); y += A.month ? month_grid(y) : week_strip(y);
  const CalEv *l[64]; int n = calx_day(A.sel, l, 64); for (int i = 0; i < n; i++) cl[i] = *l[i]; ncl = n;
  { time_t q = (time_t)A.sel; struct tm b; localtime_r(&q, &b); static const char *const LD[7] = { "Domingo", "Segunda", "Ter\xc3\xa7""a", "Quarta", "Quinta", "Sexta", "S\xc3\xa1""bado" }; char h[80]; int dd = (int)((A.sel - A.today) / 86400 + (A.sel > A.today ? 0.5 : -0.5)); if (dd == 0) snprintf(h, sizeof h, "Hoje"); else if (dd == 1) snprintf(h, sizeof h, "Amanh\xc3\xa3"); else snprintf(h, sizeof h, "%s, %d de %s", LD[b.tm_wday], b.tm_mday, MN[b.tm_mon]); text_draw(h, PAD, y, F_H2 - 2, 800, TXT, -0.3f, 0, ALIGN_START);
    float x = SB_W - PAD; static const char *const KN[3] = { "Filme", "S\xc3\xa9rie", "Anime" }; for (int i = 0; i < 3; i++) { x -= text_width(KN[i], F_TINY, 600, 0); text_draw(KN[i], x, y + 10, F_TINY, 600, TXT3, 0, 0, ALIGN_LEFT); gfx_circle(x - 11, y + 10 + text_line_height(F_TINY) / 2.0f, 4.5f, KC[2 - i]); x -= 34; } y += 52; }
  if (!n) { if (st < 0) spinner(SB_W / 2, y + 60, 18); else centre("Nada marcado nesse dia.", y + 40); y += 140; }
  float rh = 146; for (int i = 0; i < n; i++, y += rh) { if (y > SB_H || y + rh < top) continue; const CalEv *a = &cl[i]; int old = a->timed ? a->at <= now : day_at(a->at, 0) < A.today, bell = calx_bell(a->it.id); float w = SB_W - 2 * PAD, pk = press_k(PAD, y, w, rh - 14), iw = 190, ih = 116, tx = PAD + 8 + iw + 18, bx = SB_W - PAD - 74, tw = bx - 10 - tx;
    if (old && !a->mine) gfx_opacity_push(0.6f); gfx_rrect(PAD, y, w, rh - 14, 20, WHITE_A((int)(11 + 16 * pk))); if (a->mine) gfx_ring(PAD + 1, y + 1, w - 2, rh - 16, 19, 2.5f, ACC2 | 0xff000000u); picture(a->it.background, a->it.poster, PAD + 8, y + 8, iw, ih, 14);
    char hd[40], ln[120]; if (a->timed) { time_t at = (time_t)a->at; struct tm m; localtime_r(&at, &m); app_fmt_hm(m.tm_hour, m.tm_min, hd, sizeof hd); } else snprintf(hd, sizeof hd, "%s", a->kind == 2 ? "Estreia" : "Sai nesse dia"); gfx_circle(tx + 5, y + 14 + text_line_height(F_SMALL) / 2.0f, 5, KC[a->kind]); text_draw(hd, tx + 20, y + 14, F_SMALL, 800, ACC3, 0, tw - 20, ALIGN_START);
    int nl = text_draw_wrapped(a->it.name, tx, y + 44, tw, 2, F_SMALL + 1, 700, TXT, 0, ALIGN_START, 28); calx_line(a, ln, sizeof ln); if (a->timed && old) snprintf(ln + strlen(ln), sizeof ln - strlen(ln), " \xc2\xb7 j\xc3\xa1 saiu"); else if (a->timed && A.sel == A.today) { char lf[40]; left_txt(a, lf, sizeof lf); snprintf(ln + strlen(ln), sizeof ln - strlen(ln), " \xc2\xb7 %s", lf); } text_draw(ln, tx, y + 48 + nl * 28, F_TINY, 600, TXT3, 0, tw, ALIGN_START); if (old && !a->mine) gfx_opacity_pop();
    float by = y + (rh - 14) / 2 - 32; gfx_circle(bx + 32, by + 32, 30, bell ? ACC | 0xff000000u : WHITE_A(20)); icon_draw(bell ? "lm_bell_on" : "lm_bell", bx + 15, by + 15, 34, bell ? ACC_FG : WHITE_A(210)); hit_add(PAD, y, bx - PAD - 4, rh - 14, focus, NULL, 100, i); hit_act(bx - 4, by - 8, 74, 80, bell_act, i, 0); }
  s->max = y + s->pos - (SB_H - INS_B - BAR_H - ctx_room()) + 20; if (s->max < 0) s->max = 0; gfx_clip_pop(); }
static float chips(float y, Scroll *s, int n, const char *(*nm)(int), int on, HitFn act) { ph_drag(0, y - 4, SB_W, 64, s, 0); scroll_tick(s); float x = PAD - s->pos, x0 = x; for (int i = 0; i < n; i++) x += chip(x, y, nm(i), i == on, act, i, 0) + 10; s->max = (x - x0) - 10 - (SB_W - 2 * PAD); if (s->max < 0) s->max = 0; return 56 + 14; }
static const char *sea_nm(int i) { static const char *const S[4] = { "Inverno", "Primavera", "Ver\xc3\xa3o", "Outono" }; static char b[6][40]; int y, q; season_at(i, &y, &q); snprintf(b[i], 40, "%s %d", S[q], y); return b[i]; }
static void sea_grid(float y) {
  const ItemList *l; int n = sea_items(&l); if (n <= 0) { if (n == -1) for (int i = 0; i < 6; i++) { float w = (SB_W - 2 * PAD - 28) / 3; ph_box(PAD + (i % 3) * (w + 14), y + (i / 3) * (w * 1.5f + 14), w, w * 1.5f, 14); } else centre(n == -2 ? "O AniList n\xc3\xa3o respondeu agora. Tentando de novo em instantes." : "Nenhum anime desse g\xc3\xaanero nessa temporada.", y + 60); return; }
  Scroll *s = &A.v[1]; ph_drag(0, y, SB_W, SB_H - y, s, 1); scroll_tick(s); gfx_clip_push(0, y, SB_W, SB_H - y); float h = poster_grid(l, y - s->pos, focus, 101, A.fr == 101 ? A.fi : -1); gfx_clip_pop(); s->max = h - (SB_H - INS_B - BAR_H - ctx_room() - y) + 20; if (s->max < 0) s->max = 0; }
static void sea_draw(float top) { sea_grid(top + 146); chips(top, &A.seaS, 6, sea_nm, A.si, sea_act); chips(top + 70, &A.genS, ANIX_GENRES, anix_genre_name, A.gi, gen_act); }
static void draw(void) {
  gfx_rect(0, 0, SB_W, SB_H, col_mix(PAGE | 0xff000000u, ACC | 0xff000000u, 0.10f)); 
  float e = A.in.v, top = INS_T + 108; gfx_opacity_push(0.15f + 0.85f * e); if (A.page == 0) cal_draw(top); else sea_draw(top); gfx_opacity_pop();
  if (!A.page) { ctx_row(mode_act); ctx_add("Semana", !A.month); ctx_add("M\xc3\xaas", A.month); ctx_slide(mode_act, 2); ctx_pinned(); }
  top_bar(A.page ? "Temporadas" : "Calend\xc3\xa1rio", 1, 0); }
static void tick(float dt) { tween_tick(&A.in, dt); }
void ph_anime_page(int i) { if (i != A.page) { A.page = i; A.fr = -1; } } /* (0 the calendar, 1 the seasons: told before the page opens) */
static void enter(const void *p) { (void)p; bg_clear(); if (A.in.v < 1) { tween_set(&A.in, 0); tween_to(&A.in, 1, 0.3f, EASE_OUT); } }
static void leave(void) {}
static int key(int k) { if (k == K_OK) { const Item *it = focused_(); if (it) { Item c = *it; app_open_item(&c); } return 1; } if (k == K_CH_UP) { scroll_top(&A.v[A.page]); return 1; } return 0; }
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

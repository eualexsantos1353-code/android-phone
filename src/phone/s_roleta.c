/* Lumen: the Roulette on the phone, a sheet: films, series or both, a genre, then a reel of posters that spins and stops
   on one title not watched yet. The winner is drawn before the reel turns (as the TV's, screens/roleta.c) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "phone/phone.h"
#include "core/i18n.h"
#include "core/store.h"
#include "ui/text.h"
#include "ui/img.h"
#include "ui/icon.h"
#include "ui/widgets.h"
#define REEL 24
#define WIN 20
#define SPIN 4.2f
static const char *const GN[] = { "", "Action", "Adventure", "Animation", "Comedy", "Crime", "Documentary", "Drama", "Family", "Fantasy", "Horror", "Mystery", "Romance", "Sci-Fi", "Thriller", "War" };
#define NG (int)(sizeof GN / sizeof *GN)
static struct { int st, kind, gi, pend, n, tried, tick; unsigned tok, rs; Item pool[320], reel[REEL]; double t0; Scroll g; char last[12][SB_ID]; int nl; } R; /* st 0 choosing, 1 asking, 2 spinning, 3 stopped, 4 nothing */
static unsigned rnd(unsigned n) { if (!R.rs) R.rs = (unsigned)(app_now() * 1000003.0) | 1u; R.rs ^= R.rs << 13; R.rs ^= R.rs >> 17; R.rs ^= R.rs << 5; return n ? R.rs % n : 0; }
static void ask(int first);
static void draw_one(void) { int free_[320], k = 0; for (int pass = 0; pass < 2 && !k; pass++) for (int i = 0; i < R.n; i++) { int was = 0; for (int q = 0; q < R.nl && !pass; q++) was |= !strcmp(R.last[q], R.pool[i].id); if (!was && !lib_item_watched(&R.pool[i])) free_[k++] = i; }
  if (k < 4 && !R.tried) { R.tried = 1; ask(1); return; } if (!k) { R.st = 4; return; } int w = free_[rnd((unsigned)k)]; for (int i = 0; i < REEL; i++) R.reel[i] = R.pool[k > 1 ? free_[rnd((unsigned)k)] : w]; R.reel[WIN] = R.pool[w];
  snprintf(R.last[R.nl < 12 ? R.nl++ : (int)rnd(12)], SB_ID, "%s", R.pool[w].id); R.st = 2; R.t0 = app_now(); R.tick = 0; accent_tint_fetch(R.pool[w].id, R.pool[w].poster, R.pool[w].logo); }
static void on_page(ItemList *l, int more, void *ud) { (void)more; if ((unsigned)(uintptr_t)ud != R.tok) { if (l) itemlist_free(l); return; }
  if (l) { for (int i = 0; i < l->n && R.n < 320; i++) { const Item *it = &l->items[i]; if (!it->id[0] || !it->poster[0] || (strcmp(it->type, "movie") && strcmp(it->type, "series"))) continue; int dup = 0; for (int q = 0; q < R.n; q++) dup |= !strcmp(R.pool[q].id, it->id); if (!dup) R.pool[R.n++] = *it; } itemlist_free(l); } if (--R.pend <= 0) draw_one(); }
static void ask(int first) { R.st = 1; R.tok++; R.pend = 1; for (int t = 0; t < 2; t++) { if ((!t && R.kind == 2) || (t && R.kind == 1)) continue; static CatalogDef d[4]; int n = sb_disc_defs_f(d, 4, t ? "series" : "movie", GN[R.gi]); if (n <= 0) continue; R.pend++; sb_catalog_page(&d[0], !first && d[0].skip ? (int)rnd(4) * 100 : 0, on_page, (void *)(uintptr_t)R.tok); } if (--R.pend <= 0) draw_one(); }
static void spin_act(int a, int b) { (void)a; (void)b; if (R.st == 1 || R.st == 2) return; R.n = 0; R.tried = 0; pplat_haptic_k(HK_POP, 0.7f); ask(0); }
static void kind_act(int k, int b) { (void)b; if (R.st == 1 || R.st == 2) return; R.kind = k; char v[4]; snprintf(v, sizeof v, "%d", k); store_set("roletaKind", v); if (R.st >= 3) R.st = 0; }
static void gen_act(int g, int b) { (void)b; if (R.st == 1 || R.st == 2) return; R.gi = g; store_set("roletaGenre", GN[g]); if (R.st >= 3) R.st = 0; }
static void open_act(int a, int b) { (void)a; (void)b; if (R.st != 3) return; Item it = R.reel[WIN]; ph_sheet_close(); app_open_item(&it); }
static void poster(const Item *it, float cx, float y, float h, float a) { float w = h * 2 / 3; GLuint t = img_get_shaped(it->poster, 220, 330, 18, 1); if (!t || !ph_picture(t, cx - w / 2, y, w, h, 18, WHITE_A((int)(255 * a)))) ph_box(cx - w / 2, y, w, h, 18); }
static void draw(float a) { float h = 960 + INS_B; if (h > SB_H - INS_T - 30) h = SB_H - INS_T - 30; float y = sheet_panel(h, a), x = PAD; int busy = R.st == 1 || R.st == 2; text_draw("Roleta", PAD, y + 36, F_H1 - 4, 800, TXT, -0.4f, 0, ALIGN_START); text_draw("N\xc3\xa3o sabe o que ver? Gira que eu escolho.", PAD, y + 90, F_SMALL, 500, TXT3, 0, SB_W - 2 * PAD, ALIGN_START);
  if (busy) gfx_opacity_push(0.45f); static const char *const K[3] = { "Tudo", "Filmes", "S\xc3\xa9ries" }; for (int i = 0; i < 3; i++) x += chip(x, y + 136, K[i], R.kind == i, kind_act, i, 0) + 10;
  { ph_drag(0, y + 204, SB_W, 64, &R.g, 0); scroll_tick(&R.g); gfx_clip_push(14, y + 200, SB_W - 28, 70); float gx = PAD - R.g.pos, x0 = gx; for (int i = 0; i < NG; i++) gx += chip(gx, y + 206, i ? T(GN[i]) : "Qualquer g\xc3\xaanero", R.gi == i, gen_act, i, 0) + 10; gfx_clip_pop(); R.g.max = gx - x0 - 10 - (SB_W - 2 * PAD); if (R.g.max < 0) R.g.max = 0; } if (busy) gfx_opacity_pop();
  float ry = y + 300, ph = h - INS_B - 300 - 220; if (ph > 390) ph = 390; if (ph < 200) ph = 200; float step = ph * 2 / 3 + 20, mid = SB_W / 2; gfx_clip_push(14, ry - 14, SB_W - 28, ph + 28);
  if (R.st == 0) { float r = ph * 0.32f; gfx_circle(mid, ry + ph / 2, r, col_alpha(ACC, 0.22f)); gfx_ring(mid - r, ry + ph / 2 - r, 2 * r, 2 * r, r, 3, ACC2 | 0xff000000u); icon_draw("p_play", mid - 36, ry + ph / 2 - 36, 72, WHITE_A(235)); hit_act(mid - r, ry + ph / 2 - r, 2 * r, 2 * r, spin_act, 0, 0); }
  else if (R.st == 1) spinner(mid, ry + ph / 2, 24);
  else if (R.st == 4) text_draw_wrapped("Nada novo com esse filtro. Tenta outro g\xc3\xaanero.", mid, ry + ph / 2 - 30, SB_W - 120, 3, F_BODY, 600, TXT2, 0, ALIGN_CENTER, 36);
  else { float u = R.st == 3 ? 1 : (float)((app_now() - R.t0) / SPIN); if (u >= 1 && R.st == 2) { R.st = 3; pplat_haptic_k(HK_POP, 1); } if (u > 1) u = 1; float e = 1 - powf(1 - u, 4), pos = e * WIN; int now = (int)(pos + 0.5f); if (now != R.tick) { R.tick = now; if (u < 1) pplat_haptic_k(HK_TICK, 0.35f); }
    for (int i = 0; i < REEL; i++) { float cx = mid + (i - pos) * step, d = fabsf(i - pos); if (cx < -step || cx > SB_W + step) continue; float s = 1 - 0.16f * (d > 1 ? 1 : d); gfx_scale_push(s, s, cx, ry + ph / 2); poster(&R.reel[i], cx, ry, ph, d > 1.2f ? 0.55f : 1); if (R.st == 3 && i == WIN) gfx_ring(cx - ph / 3 - 4, ry - 4, ph * 2 / 3 + 8, ph + 8, 22, 5, ACC2 | 0xff000000u); gfx_scale_pop(); }
    if (R.st == 3) hit_act(mid - ph / 3, ry, ph * 2 / 3, ph, open_act, 0, 0); }
  gfx_clip_pop(); float by = ry + ph + 24; if (R.st == 3) text_draw(R.reel[WIN].name, mid, by, F_H2 - 4, 800, TXT, -0.3f, SB_W - 2 * PAD, ALIGN_CENTER); by += 56;
  float bw = (SB_W - 2 * PAD - 16) / 2; if (R.st == 3) { button(PAD, by, bw, 80, "restart", "Girar de novo", 0, spin_act, 0, 0); button(PAD + bw + 16, by, bw, 80, "play", "Abrir", 2, open_act, 0, 0); } else button(PAD, by, SB_W - 2 * PAD, 80, "p_play", busy ? "Girando\xe2\x80\xa6" : "Girar", 2, spin_act, 0, 0); }
static void gone(void) { R.tok++; R.st = 0; }
static const PhSheet sheet = { draw, NULL, gone };
void ph_roleta_open(void) { R.st = 0; R.kind = atoi(store_get("roletaKind", "0")); if (R.kind < 0 || R.kind > 2) R.kind = 0; const char *g = store_get("roletaGenre", ""); R.gi = 0; for (int i = 1; i < NG; i++) if (!strcmp(GN[i], g)) R.gi = i; ph_sheet_open(&sheet); }

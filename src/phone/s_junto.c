/* Lumen: "Assistir junto": a room with a code of six digits where every phone plays the same title from its own sources,
   at the same moment: a pause, a jump or another episode on one is on all; one that is loading is waited for. The room
   lives on a small server (junto/server.js) that keeps only the title, the moment and the names: never a stream or a link.
   One thread waits for the room's news (a held request); everything else is here, on the main thread. */
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "phone/phone.h"
#include "core/json.h"
#include "core/net.h"
#include "core/store.h"
#include "core/profiles.h"
#include "core/video.h"
#include "screens/player.h"
#include "ui/text.h"
#include "ui/icon.h"
#include "ui/widgets.h"
#define JUNTO_HOST "https://lumen-junto-alexs.onrender.com"
#define NM 12
extern const char *player_vid(void);
extern int player_is_trailer(void); extern float player_speed_now(void); extern void player_speed_set(float s);
int pplat_share_text(const char *t);

static struct { int on, busy, inflight, play, run, ap, n, evN, openWant, applying, live, st, wasOpen; char code[8], type[16], id[120], vid[160], name[130], line[90]; double pos, at; char nm[NM][40], ms[NM][8]; int me[NM]; char local[300]; double okAt, pzAt, loadAt, lastPos, lastT, driftAt, fixAt, lag, openAt; float rate; int q; char err[120]; } J;
static struct { int pad, shown, title; char buf[8]; double at; } U; /* title: opened from a title's page (its Play starts the room) */
static char meId[20];
static const char *host(void) { const char *e = getenv("SB_JUNTO"); if (e) return e; const char *h = store_get("juntoServer", ""); return *h ? h : JUNTO_HOST; }
static void me_make(void) { if (meId[0]) return; unsigned char b[8] = { 0 }; FILE *f = fopen("/dev/urandom", "rb"); if (!f || fread(b, 1, 8, f) != 8) { unsigned long long t = (unsigned long long)time(NULL) * 1000003ull ^ (unsigned long long)(size_t)&b; memcpy(b, &t, 8); } if (f) fclose(f); for (int i = 0; i < 8; i++) snprintf(meId + 2 * i, 3, "%02x", b[i]); }

/* ---- the waiting thread: asks "anything since v?", held by the server up to 20 s ---- */
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER; static struct { int gen, since; char base[200]; char *news; int gone; } W; static int thr;
static void *wait_run(void *a) { (void)a; int fails = 0; for (;;) { pthread_mutex_lock(&mu); int g = W.gen, on = W.base[0] != 0; char u[300]; snprintf(u, sizeof u, "%s&since=%d", W.base, W.since); pthread_mutex_unlock(&mu); if (!on) { usleep(200000); fails = 0; continue; }
    size_t n; int st; unsigned char *b = net_fetch_sync_hdr(u, NULL, &n, &st, 32000); cJSON *j = b ? cJSON_Parse((const char *)b) : NULL; int v = (int)js_num(j, "v", 0); cJSON_Delete(j);
    pthread_mutex_lock(&mu); int mine = g == W.gen; if (mine && v > 0) { fails = 0; W.since = v; free(W.news); W.news = (char *)b; b = NULL; } else if (mine && (st == 404 || st == 410)) { W.gone = 1; W.base[0] = 0; } else if (mine) fails++; pthread_mutex_unlock(&mu); free(b); if (mine && fails) usleep(fails > 5 ? 4000000 : 700000 * (useconds_t)fails); else usleep(40000); } return NULL; }
static void wait_on(void) { pthread_mutex_lock(&mu); W.gen++; W.since = 0; W.gone = 0; free(W.news); W.news = NULL; if (J.on) snprintf(W.base, sizeof W.base, "%.120s/r/%s/w?me=%s", host(), J.code, meId); else W.base[0] = 0; pthread_mutex_unlock(&mu); if (!thr) { pthread_t t; if (!pthread_create(&t, NULL, wait_run, NULL)) { pthread_detach(t); thr = 1; } } }

/* ---- what the room says ---- */
static double target(void) { return J.run ? J.pos + (app_now() - J.at) : J.pos; }
static int same_title(const char *id, const char *vid) { return J.id[0] && !strcmp(id, J.id) && (!strcmp(J.type, "movie") || !strcmp(vid, J.vid)); }
static void took(const cJSON *j) { if (!j || !js_str(j, "room", "")[0]) return; const cJSON *t = js_obj(j, "t"), *ev = js_obj(j, "ev"), *m; J.play = js_bool(j, "play", 0); J.run = js_bool(j, "run", 0); J.pos = js_num(j, "pos", 0); J.at = app_now(); char was[300]; snprintf(was, sizeof was, "%s|%s", J.id, J.vid);
  snprintf(J.type, sizeof J.type, "%s", js_str(t, "type", "")); snprintf(J.id, sizeof J.id, "%s", js_str(t, "id", "")); snprintf(J.vid, sizeof J.vid, "%s", js_str(t, "vid", "")); snprintf(J.name, sizeof J.name, "%s", js_str(t, "name", "")); snprintf(J.line, sizeof J.line, "%s", js_str(t, "line", ""));
  J.n = 0; cJSON_ArrayForEach(m, js_arr(j, "m")) { if (J.n == NM) break; snprintf(J.nm[J.n], sizeof J.nm[0], "%s", js_str(m, "name", "")); snprintf(J.ms[J.n], sizeof J.ms[0], "%s", js_str(m, "st", "")); J.me[J.n++] = js_bool(m, "me", 0); }
  int n = (int)js_num(ev, "n", 0), mine = js_bool(ev, "mine", 0), first = J.evN < 0; const char *k = js_str(ev, "kind", ""), *who = js_str(ev, "name", ""); char now[300]; snprintf(now, sizeof now, "%s|%s", J.id, J.vid);
  if (J.id[0] && strcmp(was, now) && strcmp(now, J.local)) { J.openWant = 1; } /* (chosen on another phone) */
  if (n != J.evN && !first && !mine && who[0]) { static char x[260]; x[0] = 0; if (!strcmp(k, "join")) snprintf(x, sizeof x, "%s entrou na sala", who); else if (!strcmp(k, "leave")) snprintf(x, sizeof x, "%s saiu da sala", who); else if (!strcmp(k, "pause")) snprintf(x, sizeof x, "%s pausou", who); else if (!strcmp(k, "play")) snprintf(x, sizeof x, "%s deu o play", who); else if (!strcmp(k, "seek")) { int s = (int)J.pos; if (s >= 3600) snprintf(x, sizeof x, "%s foi para %d:%02d:%02d", who, s / 3600, s / 60 % 60, s % 60); else snprintf(x, sizeof x, "%s foi para %d:%02d", who, s / 60, s % 60); } else if (!strcmp(k, "title")) snprintf(x, sizeof x, "%s escolheu %.120s", who, J.name); if (x[0]) toast(x, 2200, NULL); } J.evN = n; }
static void quit(const char *why) { if (J.rate != 1 && J.on) video_set_rate(1); int q = J.q; memset(&J, 0, sizeof J); J.q = q; J.rate = 1; if (why) { snprintf(J.err, sizeof J.err, "%s", why); toast(why, 3000, NULL); } wait_on(); }
static const char *why_of(int st) { return st == 404 || st == 410 ? "Essa sala n\xc3\xa3o existe mais" : st == 409 ? "A sala est\xc3\xa1 cheia" : st == 429 ? "Muitas tentativas, espera um pouco" : "O servidor das salas n\xc3\xa3o respondeu"; }
static int entGen; /* (an answer to a room given up meanwhile is dropped) */
static void entered(int st, const unsigned char *b, size_t len, void *ud) { (void)len; if ((int)(intptr_t)ud != entGen) return; J.busy = 0; cJSON *j = st == 200 ? cJSON_Parse((const char *)b) : NULL; const char *c = js_str(j, "room", ""); if (strlen(c) != 6) { cJSON_Delete(j); snprintf(J.err, sizeof J.err, "%s", why_of(st)); U.buf[0] = 0; fprintf(stderr, "[junto] no room: %d\n", st); return; }
  int q = J.q; memset(&J, 0, sizeof J); J.q = q; J.rate = 1; J.on = 1; J.wasOpen = player_open(); J.evN = -1; J.st = -1; J.ap = -1; snprintf(J.code, sizeof J.code, "%s", c); U.pad = 0; U.buf[0] = 0; took(j); cJSON_Delete(j); wait_on(); pplat_haptic_k(HK_POP, 0.7f); fprintf(stderr, "[junto] in the room, %d there\n", J.n); }
static void post(const char *path, cJSON *o, NetCb cb, void *ud, int ms) { me_make(); cJSON_AddStringToObject(o, "me", meId); const Profile *p = profiles_get(profiles_active()); cJSON_AddStringToObject(o, "name", p && p->name[0] ? p->name : "Algu\xc3\xa9m"); char u[300]; snprintf(u, sizeof u, "%.180s%s", host(), path); char *t = cJSON_PrintUnformatted(o); cJSON_Delete(o); if (t) net_post_hdr_t(u, t, "application/json", NULL, ms, cb, ud); free(t); }
static void sent(int st, const unsigned char *b, size_t len, void *ud) { (void)len; if ((int)(intptr_t)ud != entGen || !J.on) return; if (J.inflight > 0) J.inflight--; if (st == 404 || st == 410) { quit(why_of(st)); return; } if (st != 200 || J.inflight) return; cJSON *j = cJSON_Parse((const char *)b); if (j) { pthread_mutex_lock(&mu); int older = (int)js_num(j, "v", 0) < W.since; pthread_mutex_unlock(&mu); if (!older) took(j); } cJSON_Delete(j); }
static cJSON *msg(const char *what, double pos) { cJSON *o = cJSON_CreateObject(); cJSON_AddStringToObject(o, "do", what); cJSON_AddNumberToObject(o, "q", ++J.q); cJSON_AddNumberToObject(o, "pos", pos); return o; }
static void say(cJSON *o) { char p[24]; snprintf(p, sizeof p, "/r/%s", J.code); J.inflight++; post(p, o, sent, (void *)(intptr_t)entGen, 12000); }
static void nothing(int st, const unsigned char *b, size_t len, void *ud) { (void)st; (void)b; (void)len; (void)ud; }
static void enter(const char *code) { if (J.busy) return; if (J.on) { char p[24]; snprintf(p, sizeof p, "/r/%s", J.code); post(p, msg("leave", 0), nothing, NULL, 8000); quit(NULL); } J.busy = 1; J.err[0] = 0; U.at = app_now(); entGen++; char p[24]; if (code) { snprintf(p, sizeof p, "/r/%s", code); post(p, msg("join", 0), entered, (void *)(intptr_t)entGen, 90000); } else post("/new", msg("new", 0), entered, (void *)(intptr_t)entGen, 90000); } /* (a server asleep takes up to a minute to wake) */

/* ---- keeping the film at the room's moment ---- */
static void rate(float r) { if (r == J.rate) return; J.rate = r; video_set_rate(r); }
static void apply(int cmd, double pos) { J.applying = 1; J.okAt = 0; player_cast(cmd, pos); rate(1); }
static void open_now(void) { J.openWant = 0; if (cast_connected()) { toast("Desconecte a TV para assistir junto no celular", 3000, NULL); return; } char ty[16], id[120], vid[160]; player_cast_ident(ty, sizeof ty, id, sizeof id, vid, sizeof vid); snprintf(J.local, sizeof J.local, "%s|%s", J.id, J.vid); J.live = 0; J.st = -1; J.applying = 0; J.lag = 0; if (player_open() && same_title(id, vid)) return; ph_sheet_close(); J.openAt = app_now(); double p = target(); player_cast_best(J.type, J.id, J.vid, p > 20 ? p : 0); }
void ph_junto_tick(void) {
  char *nw = NULL; int gone = 0; pthread_mutex_lock(&mu); if (J.inflight == 0) { nw = W.news; W.news = NULL; } gone = W.gone; W.gone = 0; pthread_mutex_unlock(&mu); if (nw) { if (J.on) { cJSON *j = cJSON_Parse(nw); if (!strcmp(js_str(j, "room", ""), J.code)) took(j); cJSON_Delete(j); } free(nw); }
  if (!J.on) return; if (gone) { quit("A sala foi encerrada"); return; } double now = app_now();
  if (J.openWant && (!player_open() || !player_closing())) { open_now(); return; }
  double pos, d; int cs = player_cast_state(&pos, &d, NULL, 0); char ty[16], id[120], vid[160], loc[300]; player_cast_ident(ty, sizeof ty, id, sizeof id, vid, sizeof vid); int live = cs == 2 || cs == 3; snprintf(loc, sizeof loc, "%s|%s", id, vid);
  if (!id[0]) { if (J.wasOpen) { J.wasOpen = 0; J.local[0] = 0; J.live = 0; J.applying = 0; rate(1); } if (J.st != 0) { J.st = 0; cJSON *o = msg("st", 0); cJSON_AddStringToObject(o, "st", "out"); say(o); } return; } if (!J.wasOpen && U.shown) ph_sheet_close(); J.wasOpen = 1;
  if (!strcmp(ty, "tv") || !strcmp(ty, "channel") || !strcmp(ty, "other")) return; /* (films and episodes only) */
  if (!same_title(id, vid)) { if (live && strcmp(loc, J.local)) { /* another title chosen here: the room goes to it */ snprintf(J.local, sizeof J.local, "%s", loc); snprintf(J.type, sizeof J.type, "%s", ty); snprintf(J.id, sizeof J.id, "%s", id); snprintf(J.vid, sizeof J.vid, "%s", vid); char ti[130]; double a, b; player_cast_state(&a, &b, ti, sizeof ti); extern void player_facts(char *, size_t); char fx[200]; player_facts(fx, sizeof fx); cJSON *o = msg("title", pos), *t = cJSON_AddObjectToObject(o, "t"); cJSON_AddStringToObject(t, "type", ty); cJSON_AddStringToObject(t, "id", id); cJSON_AddStringToObject(t, "vid", vid); cJSON_AddStringToObject(t, "name", ti); cJSON_AddStringToObject(t, "line", !strcmp(ty, "movie") ? "" : fx); cJSON_AddBoolToObject(o, "play", cs == 2); say(o); J.play = J.run = J.ap = cs == 2; J.pos = pos; J.at = now; J.live = 1; J.st = 1; J.applying = 0; J.lastPos = pos; J.lastT = now; } return; }
  if (strcmp(J.local, loc)) { snprintf(J.local, sizeof J.local, "%s", loc); J.live = 0; J.st = -1; J.applying = 0; }
  /* how this phone is, for the others: ready, loading (after a moment: a short stall is nobody's business), or out */
  if (live || cs == 4) J.loadAt = 0; else if (!J.loadAt) J.loadAt = now; int st = cs == 5 ? 0 : live || cs == 4 ? 1 : now - J.loadAt > 1.2 || J.st < 0 ? 2 : J.st; if (st != J.st) { J.st = st; static const char *const S[3] = { "out", "ok", "load" }; cJSON *o = msg("st", pos); cJSON_AddStringToObject(o, "st", S[st]); say(o); }
  if (!live) { J.okAt = 0; J.lastT = now; return; } if (J.inflight) return;
  if (!J.okAt) J.okAt = now; double err = target() - pos;
  if (!J.live) { /* just in: to the room's moment, playing or not as it is */ J.live = 1; J.ap = J.run; if ((cs == 2) != J.run) apply(J.run ? 2 : 1, 0); if (fabs(err) > 2) { apply(3, target() + (J.run ? 1 : 0)); J.fixAt = now; } J.applying = 1; J.lastPos = pos; J.lastT = now; if (player_speed_now() != 1) player_speed_set(1); return; }
  if (J.applying) { if (now - J.okAt > 1.0) { J.applying = 0; if ((cs == 2) != J.ap) { static double again; if (now - again > 3) { again = now; apply(J.ap ? 2 : 1, 0); } } } J.lastPos = pos; J.lastT = now; J.driftAt = now + 1; return; } /* (what was asked of the player is still settling: nothing it does now is the person's) */
  int loc2 = cs == 2; double jump = pos - (J.lastPos + (loc2 ? now - J.lastT : 0)); J.lastPos = pos; J.lastT = now;
  if (J.run != J.ap) { J.ap = J.run; if (loc2 != J.run) { apply(J.run ? 2 : 1, 0); if (fabs(err) > 1.5) player_cast(3, J.run ? target() + J.lag : J.pos); } return; }
  if (fabs(jump) > 2.5) { J.pos = pos; J.at = now; J.driftAt = now + 2; rate(1); say(msg("seek", pos)); return; }
  if (loc2 == J.ap) J.pzAt = 0; else if (!loc2) { if (!J.pzAt) J.pzAt = now; if (now - J.pzAt < 0.45) return; J.pzAt = 0; } /* (the player's own short hold around a jump is no pause) */
  if (loc2 != J.ap) { if (loc2 && J.play) { apply(1, 0); toast("Esperando quem est\xc3\xa1 carregando", 1800, NULL); return; } J.play = J.run = J.ap = loc2; J.pos = pos; J.at = now; rate(1); say(msg(loc2 ? "play" : "pause", pos)); return; }
  if (fabs(err) > 3 && !J.run && now - J.fixAt > 3) { J.fixAt = now; apply(3, J.pos); return; }
  if (now < J.driftAt) return; J.driftAt = now + 0.5; if (!J.run) return; if (player_speed_now() != 1) player_speed_set(1);
  if (fabs(err) > 2) { if (now - J.fixAt < 8) return; if (J.fixAt > 0 && now - J.fixAt < 25) { J.lag += err; if (J.lag < 0) J.lag = 0; if (J.lag > 6) J.lag = 6; } J.fixAt = now; fprintf(stderr, "[junto] %.1f s off: jumping\n", err); apply(3, target() + J.lag); } /* (a jump takes its time to play again: the next one aims that much ahead) */
  else if (fabs(err) > 0.4) rate(err > 0 ? 1.06f : 0.94f); else if (fabs(err) < 0.15) rate(1); }

/* ---- the sheet ---- */
static const PhSheet sheet;
int ph_junto_on(void) { return J.on; }
void ph_junto_join(const char *code) { if (strlen(code) != 6 || strspn(code, "0123456789") != 6) return; if (J.on && !strcmp(J.code, code)) { ph_sheet_open(&sheet); return; } U.pad = 0; ph_sheet_open(&sheet); enter(code); }
static void new_act(int a, int b) { (void)a; (void)b; enter(NULL); }
static void pad_open(int a, int b) { (void)b; U.pad = a; U.buf[0] = 0; J.err[0] = 0; }
static void dig_act(int d, int b) { (void)b; size_t l = strlen(U.buf); pplat_haptic_k(HK_TICK, 0.4f); if (d < 0) { if (l) U.buf[l - 1] = 0; return; } if (l < 6 && !J.busy) { J.err[0] = 0; U.buf[l] = (char)('0' + d); U.buf[l + 1] = 0; if (l == 5) enter(U.buf); } }
static void share_act(int a, int b) { (void)a; (void)b; char t[400]; snprintf(t, sizeof t, "Vem assistir comigo no Lumen%s%s! Toque aqui: %.180s/%s ou digite o c\xc3\xb3""digo %s", J.name[0] ? ": " : "", J.name, host(), J.code, J.code); pplat_share_text(t); }
static void go_act(int a, int b) { (void)a; (void)b; J.local[0] = 0; open_now(); }
static void first_act(int a, int b) { (void)a; (void)b; extern void title_play(int a, int b); ph_sheet_close(); title_play(0, 0); }
static void out_act(int a, int b) { (void)a; (void)b; char p[24]; snprintf(p, sizeof p, "/r/%s", J.code); post(p, msg("leave", 0), nothing, NULL, 8000); entGen++; quit(NULL); ph_sheet_close(); }
static void cancel_act(int a, int b) { (void)a; (void)b; entGen++; J.busy = 0; U.buf[0] = 0; }
static void host_act(int a, int b) { (void)a; (void)b; char *c = SDL_GetClipboardText(); char h[200] = ""; if (c && !strncmp(c, "https://", 8)) { size_t n = 8 + strcspn(c + 8, "/ \n\r\t?#"); if (n < sizeof h) { memcpy(h, c, n); h[n] = 0; } } SDL_free(c); if (h[0]) { store_set("juntoServer", h); J.err[0] = 0; toast("Endere\xc3\xa7o do servidor trocado", 2000, NULL); } else toast("Copie primeiro o endere\xc3\xa7o que come\xc3\xa7""a com https://", 2600, NULL); }
static void draw(float a) { U.shown = 1; float cw = SB_W - 2 * PAD; int wide = SB_W > SB_H; char t[260];
  if (J.busy) { float y = sheet_panel(320 + INS_B, a) + 60; text_draw("Assistir junto", SB_W / 2, y, F_H2, 800, TXT, -0.3f, 0, ALIGN_CENTER); spinner(SB_W / 2, y + 90, 18); int s = (int)(app_now() - U.at); text_draw(s < 5 ? "Conectando\xe2\x80\xa6" : "Acordando o servidor, pode levar 1 minuto", SB_W / 2, y + 126, F_SMALL, 600, TXT2, 0, cw, ALIGN_CENTER); button(PAD, y + 172, cw, 70, NULL, "Cancelar", 3, cancel_act, 0, 0); return; }
  if (!J.on && U.pad) { float kh = wide ? 62 : 86, g = 12, y = sheet_panel(150 + 90 + 40 + 4 * (kh + g) + INS_B + 20, a) + 40; text_draw(J.err[0] ? J.err : "Digite o c\xc3\xb3""digo da sala", SB_W / 2, y, F_BODY + 1, 700, J.err[0] ? RGB(0xef, 0x8f, 0x8a) : TXT, 0, cw, ALIGN_CENTER); y += 56; float bw = fminf(76, (cw - 60) / 6), gx = SB_W / 2 - (6 * bw + 5 * g) / 2; int l = (int)strlen(U.buf);
    for (int k = 0; k < 6; k++) { float x = gx + k * (bw + g); gfx_rrect(x, y, bw, 90, 18, WHITE_A(l > k ? 24 : 10)); gfx_ring(x, y, bw, 90, 18, l >= k ? 2 : 1, l >= k ? col_alpha(ACC2, 0.8f) : WHITE_A(24)); if (l > k) { char d[2] = { U.buf[k], 0 }; text_draw(d, x + bw / 2, y + 45 - text_line_height(F_H1) / 2.0f, F_H1, 800, TXT, 0, 0, ALIGN_CENTER); } } y += 90 + 30;
    float kw = fminf((cw - 2 * g) / 3, 220), kx = SB_W / 2 - (3 * kw + 2 * g) / 2; for (int q = 0; q < 12; q++) { if (q == 9) continue; int d = q < 9 ? q + 1 : q == 10 ? 0 : -1; float x = kx + (q % 3) * (kw + g), yy = y + (q / 3) * (kh + g); gfx_rrect(x, yy, kw, kh, kh / 2, WHITE_A(ph_pressed(x, yy, kw, kh) ? 40 : 14)); if (d >= 0) { char c[2] = { (char)('0' + d), 0 }; text_draw(c, x + kw / 2, yy + kh / 2 - text_line_height(F_H2) / 2.0f, F_H2, 700, TXT, 0, 0, ALIGN_CENTER); } else icon_draw("ph_back", x + kw / 2 - 20, yy + kh / 2 - 20, 40, WHITE_A(220)); hit_act(x, yy, kw, kh, dig_act, d, 0); } return; }
  if (!J.on) { int er = J.err[0] != 0; const char *in = "Cada um assiste no seu celular, com as pr\xc3\xb3prias fontes, e o filme fica no mesmo ponto pra todo mundo."; int nl = text_wrap_count(in, cw - 20, 4, F_SMALL + 1, 500, 0); if (nl < 1) nl = 1; float y = sheet_panel(150 + nl * 32 + 200 + (er ? 120 : 0) + INS_B, a) + 44; text_draw("Assistir junto", SB_W / 2, y, F_H2, 800, TXT, -0.3f, 0, ALIGN_CENTER); y += 54; text_draw_wrapped(in, SB_W / 2, y, cw - 20, 4, F_SMALL + 1, 500, TXT2, 0, ALIGN_CENTER, 32); y += nl * 32 + 24; if (er) { text_draw(J.err, SB_W / 2, y, F_SMALL, 700, RGB(0xef, 0x8f, 0x8a), 0, cw, ALIGN_CENTER); y += 46; }
    button(PAD, y, cw, 76, "lm_people", "Criar sala", 2, new_act, 0, 0); button(PAD, y + 88, cw, 76, NULL, "Entrar com c\xc3\xb3""digo", 3, pad_open, 1, 0); if (er) button(PAD, y + 176, cw, 64, NULL, "Colar endere\xc3\xa7o do servidor", 3, host_act, 0, 0); return; }
  int n = J.n > 6 ? 6 : J.n, inside = player_open() && J.live, first = !J.id[0] && U.title && SCR == SCR_DETAIL && !player_open(), canGo = first || (J.id[0] && !inside); float row = wide ? 46 : 58, h = 250 + n * row + 100 + (canGo ? 88 : 0) + INS_B, y = sheet_panel(h, a) + 40;
  text_draw("Sala", SB_W / 2, y, F_SMALL, 700, TXT2, 0, 0, ALIGN_CENTER); snprintf(t, sizeof t, "%.3s %.3s", J.code, J.code + 3); text_draw(t, SB_W / 2, y + 28, 64, 900, TXT, 2, 0, ALIGN_CENTER); if (J.id[0]) snprintf(t, sizeof t, "%s%s%s", J.name, J.line[0] ? " \xc2\xb7 " : "", J.line); else snprintf(t, sizeof t, "D\xc3\xaa o play em um filme ou epis\xc3\xb3""dio e ele abre para todos"); text_draw(t, SB_W / 2, y + 116, F_SMALL, 600, TXT2, 0, cw, ALIGN_CENTER); y += 164;
  for (int i = 0; i < n; i++, y += row) { const char *s = J.ms[i]; int ok = !strcmp(s, "ok"), ld = !strcmp(s, "load") || !strcmp(s, "slow"); gfx_circle(PAD + 18, y + row / 2, 7, ok ? RGB(0x5a, 0xd6, 0x8a) : ld ? RGB(0xff, 0xc0, 0x4d) : WHITE_A(70)); snprintf(t, sizeof t, "%s%s", J.nm[i], J.me[i] ? " (voc\xc3\xaa)" : ""); text_draw(t, PAD + 42, y + row / 2 - text_line_height(F_BODY) / 2.0f, F_BODY, 700, TXT, 0, cw - 280, ALIGN_LEFT); text_draw(ok ? "assistindo" : ld ? "carregando" : "na sala", SB_W - PAD - 10, y + row / 2 - text_line_height(F_SMALL) / 2.0f, F_SMALL, 600, TXT3, 0, 0, ALIGN_RIGHT); } y += 18;
  if (canGo) { button(PAD, y, cw, 76, "play", first ? "Dar o play" : "Assistir com a sala", 2, first ? first_act : go_act, 0, 0); y += 88; } float bw = (cw - 14) / 2; button(PAD, y, bw, 76, "lm_people", "Convidar", canGo ? 3 : 2, share_act, 0, 0); button(PAD + bw + 14, y, bw, 76, NULL, "Sair da sala", 3, out_act, 0, 0); }
static void gone(void) { U.pad = U.shown = 0; U.buf[0] = 0; if (J.busy) { entGen++; J.busy = 0; } J.err[0] = 0; }
static const PhSheet sheet = { draw, NULL, gone, 720 };
void ph_junto_open(int pad) { U.pad = pad == 1 && !J.on; U.title = pad == 2; U.buf[0] = 0; J.err[0] = 0; if (!J.on) { char u[220]; snprintf(u, sizeof u, "%.180s/ok", host()); net_get_timeout(u, 90000, nothing, NULL); } /* (woken while the person reads) */ ph_sheet_open(&sheet); }
static void card_act(int a, int b) { (void)a; (void)b; ph_junto_open(0); }
/* in a room: said on Home, a tap comes back to it */
float ph_junto_card(float y) { if (!J.on) return 0; float w = SB_W - 2 * PAD, h = 92, k = press_k(PAD, y, w, h); char t[200]; if (y < SB_H && y + h > 0) { gfx_rrect(PAD, y, w, h, 26, WHITE_A((int)(16 + 20 * k))); gfx_ring(PAD, y, w, h, 26, 2, ACC2 | 0xff000000u); icon_draw("lm_people", PAD + 22, y + 26, 40, ACC3 | 0xff000000u); snprintf(t, sizeof t, "Sala %.3s %.3s \xc2\xb7 %d %s", J.code, J.code + 3, J.n, J.n == 1 ? "pessoa" : "pessoas"); text_draw(t, PAD + 80, y + 18, F_BODY, 800, TXT, 0, w - 100, ALIGN_LEFT); text_draw(J.id[0] ? J.name : "Escolha o que v\xc3\xa3o assistir", PAD + 80, y + 52, F_SMALL, 500, TXT2, 0, w - 100, ALIGN_LEFT); hit_act(PAD, y, w, h, card_act, 0, 0); } return h + 32; }

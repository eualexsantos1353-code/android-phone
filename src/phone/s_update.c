/* Lumen: a newer version is out: said once a version, on Home, with what is new and one button that downloads, checks and
   installs it (core/update.c). "Depois": it stays in Settings, About. */
#include <stdio.h>
#include <string.h>
#include "phone/phone.h"
#include "core/store.h"
#include "core/update.h"
#include "screens/player.h"
#include "ui/text.h"
#include "ui/icon.h"
#include "ui/widgets.h"
static void now_act(int a, int b) { (void)a; (void)b; if (update_state() != UPD_INSTALLING) update_install(); }
static void later_act(int a, int b) { (void)a; (void)b; ph_sheet_close(); }
static void draw(float a) { const char *v = update_avail(); int n = update_note_count(); float w = SB_W - 2 * PAD - 60, hn = 0; if (n > 5) n = 5; for (int i = 0; i < n; i++) { int k = text_wrap_count(update_note(i), w, 3, F_SMALL + 1, 500, 0); hn += (k < 1 ? 1 : k) * 30 + 14; } float h = 190 + hn + 60 + 190 + INS_B, y = sheet_panel(h, a); char t[80]; snprintf(t, sizeof t, "Vers\xc3\xa3o %s dispon\xc3\xadvel", v ? v : "");
  text_draw("Atualiza\xc3\xa7\xc3\xa3o do Lumen", PAD + 14, y + 40, F_H2, 800, TXT, -0.3f, 0, ALIGN_LEFT); text_draw(t, PAD + 14, y + 86, F_SMALL, 600, ACC3, 0, 0, ALIGN_LEFT); y += 140; for (int i = 0; i < n; i++) { gfx_circle(PAD + 22, y + 15, 5, ACC2 | 0xff000000u); int k = text_draw_wrapped(update_note(i), PAD + 44, y, w, 3, F_SMALL + 1, 500, TXT2, 0, ALIGN_LEFT, 30); y += (k < 1 ? 1 : k) * 30 + 14; }
  const char *m = update_msg(); if (m && *m) text_draw(m, PAD + 14, y + 6, F_SMALL, 600, TXT, 0, SB_W - 2 * PAD - 28, ALIGN_LEFT); y += 50; int busy = update_state() == UPD_INSTALLING; button(PAD, y, SB_W - 2 * PAD, 80, "ph_down", busy ? "Baixando\xe2\x80\xa6" : "Atualizar agora", 2, now_act, 0, 0); button(PAD, y + 94, SB_W - 2 * PAD, 76, NULL, "Depois", 3, later_act, 0, 0); }
static const PhSheet sheet = { draw, NULL, NULL, 0 };
void ph_update_tick(void) { static double at; if (app_now() < 9 || app_now() - at < 2) return; at = app_now(); const char *v = update_avail(); if (!v || SCR != SCR_HOME || app_overlay || ph_sheet_on() || player_open() || !strcmp(store_get("updTold", ""), v)) return; store_set("updTold", v); ph_sheet_open(&sheet); }

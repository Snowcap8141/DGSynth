// pv_greenkey.h - Il tasto verde con il LED a cupola (START/STOP del pannello e del sequencer), con le proporzioni del tasto vero (foto del tasto, viste dall'alto):
// corpo largo il 74% della sua altezza, quattro angoli smussati e smusso lungo i quattro lati (luce in alto e a sinistra, ombra a destra e in basso). Girato di 180 gradi rispetto alla foto:
// sopra il corpo lo zoccolo nero, dritto e largo uguale; dall'alto del corpo, il LED rosso al 22%, largo circa un terzo del corpo, e una riga sottile al 42%.
// Si indica il CENTRO orizzontale (cx), l'alto (y) e l'altezza totale (h). Il LED si ridisegna da solo con led(): per lampeggiare non serve rifare tutto il tasto.
// Indipendente dall'hardware: si prova su PC.
#pragma once
#include <stdint.h>
#include "pv_gfx.h"

namespace pvkey {
using namespace pvg;

static constexpr uint16_t K_BODY = rgb(0x28, 0xA8, 0x46), K_TOP_EDGE = rgb(0x7E, 0xE2, 0x94), K_LEFT_EDGE = rgb(0x52, 0xC8, 0x6C), K_RIGHT_EDGE = rgb(0x1A, 0x80, 0x34), K_BOTTOM_EDGE = rgb(0x10, 0x62, 0x26);
static constexpr uint16_t K_GROOVE = rgb(0x12, 0x6E, 0x2A), K_GROOVE_HI = rgb(0x5C, 0xCC, 0x74);
static constexpr uint16_t K_BASE = rgb(0x14, 0x14, 0x16), L_OFF = rgb(0x5A, 0x12, 0x08), L_ON = rgb(0xFF, 0x34, 0x12), L_SHINE = rgb(0xFF, 0xB0, 0x90), L_SHINE_OFF = rgb(0x9A, 0x3A, 0x28), L_RIM = rgb(0x0C, 0x46, 0x1C);
static const int DOWN_PX = 2;
enum Glyph { G_NONE = 0, G_PLAY, G_STOP, G_PAUSE };

static inline int baseH(int h) { const int b = h * 15 / 100; return b < 7 ? 7 : b; }
static inline int capH(int h) { return h - baseH(h); }
static inline int width(int h) { return (capH(h) * 74 + 50) / 100; }
static inline int capTop(int h) { return baseH(h); }                                    // girato di 180 gradi: lo zoccolo sta in alto, il LED subito sotto, il simbolo nella parte bassa
static inline int capLen(int h, bool down) { return capH(h) - (down ? DOWN_PX : 0); }   // premuto: il corpo rientra verso lo zoccolo e si accorcia
static inline int grooveY(int h, bool down) { return capTop(h) + capLen(h, down) * 42 / 100; }
static inline int ledY(int h, bool down) { return capTop(h) + capLen(h, down) * 22 / 100; }
static inline float ledR(int h) { const float r = (float)width(h) * 0.16f; return r < 4.5f ? 4.5f : r; }

static void led(int cx, int y, int h, bool down, bool on) {
  const float r = ledR(h), fx = (float)cx, fy = (float)(y + ledY(h, down)), s = r * 0.31f;
  fillCircle(fx, fy, r + 1.6f, L_RIM);                       // l'alloggiamento: copre anche il LED di prima
  fillCircle(fx, fy, r, on ? L_ON : L_OFF);
  fillCircle(fx - s, fy - s, on ? r * 0.32f : r * 0.2f, on ? L_SHINE : L_SHINE_OFF);   // il riflesso sulla cupola
}
// Tutto il tasto, LED escluso. bg = il colore dello sfondo. Il simbolo sta nella parte sopra la riga
static void draw(int cx, int y, int h, bool down, uint16_t bg, Glyph glyph) {
  const int w = width(h), x = cx - w / 2, bh = baseH(h), H = capLen(h, down), y0 = y + capTop(h);
  const int cut = w / 9 < 2 ? 2 : w / 9, bev = w / 14 < 2 ? 2 : w / 14;   // angoli tagliati a 45 gradi e larghezza dello smusso sui lati
  fillRect(x - 1, y - 1, w + 2, h + 2, bg);
  for (int j = 0; j < H; ++j) {
    const int a = cut - j, b = cut - (H - 1 - j), inset = a > b ? (a > 0 ? a : 0) : (b > 0 ? b : 0);
    for (int i = inset; i < w - inset; ++i) {
      const int dt = j, db = H - 1 - j, dl = i - inset, dr = w - 1 - inset - i;
      int m = dt; uint16_t c = K_TOP_EDGE;                   // il lato piu' vicino decide il colore: cosi' gli spigoli degli smussi vengono a 45 gradi
      if (dl < m) { m = dl; c = K_LEFT_EDGE; }
      if (dr < m) { m = dr; c = K_RIGHT_EDGE; }
      if (db < m) { m = db; c = K_BOTTOM_EDGE; }
      put(x + i, y0 + j, m < bev ? c : K_BODY);
    }
  }
  dirty(x, y0, w, H);
  idle();
  const int gy = y + grooveY(h, down);
  fillRect(x + bev, gy, w - 2 * bev, 1, K_GROOVE);           // la riga che divide il corpo
  fillRect(x + bev, gy + 1, w - 2 * bev, 1, K_GROOVE_HI);
  const int baseY = y;
  fillRect(x, baseY, w, bh, K_BASE);                        // lo zoccolo: dritto, largo come il corpo, senza finestrella (scelta utente)
  const uint16_t white = rgb(0xFF, 0xFF, 0xFF);
  const int sy = (gy + 2 + y0 + H) / 2;                      // il simbolo resta dritto: un triangolo capovolto indicherebbe il contrario
  if (glyph == G_STOP) fillRect(cx - 4, sy - 4, 8, 8, white);
  else if (glyph == G_PAUSE) { fillRect(cx - 5, sy - 4, 3, 9, white); fillRect(cx + 2, sy - 4, 3, 9, white); }
  else if (glyph == G_PLAY) for (int dx = -4; dx <= 5; ++dx) { const int t = 5 * (5 - dx) / 9; fillRect(cx + dx, sy - t, 1, 2 * t + 1, white); }
}

// ---- il tasto rosso di SAVE: stesso tasto e stesse proporzioni, ma rosso e sdraiato, con lo zoccolo e il LED a sinistra ----
// Il LED ha il cerchio bianco. x, y, len e h sono il rettangolo a disposizione: lo spessore del tasto viene dalle proporzioni di len, e il tasto sta al centro di h.
// La luce resta in alto e a sinistra, come sul tasto verde: gli smussi non ruotano insieme al tasto.
static constexpr uint16_t KR_BODY = rgb(0xC4, 0x20, 0x20), KR_TOP_EDGE = rgb(0xF4, 0x8A, 0x80), KR_LEFT_EDGE = rgb(0xE0, 0x5C, 0x54), KR_RIGHT_EDGE = rgb(0x94, 0x16, 0x16), KR_BOTTOM_EDGE = rgb(0x72, 0x0E, 0x10);
static constexpr uint16_t KR_GROOVE = rgb(0x7E, 0x12, 0x14), KR_GROOVE_HI = rgb(0xE6, 0x6E, 0x64), KR_RING = rgb(0xFF, 0xFF, 0xFF);

static void ledH(int x, int y, int len, int h, bool down, bool on) {
  const float r = ledR(len), fx = (float)(x + baseH(len) + capLen(len, down) * 22 / 100), fy = (float)y + (float)h / 2.f, s = r * 0.31f;
  fillCircle(fx, fy, r + 2.f, KR_RING);                      // il cerchio bianco
  fillCircle(fx, fy, r, on ? L_ON : L_OFF);
  fillCircle(fx - s, fy - s, on ? r * 0.32f : r * 0.2f, on ? L_SHINE : L_SHINE_OFF);
}
// Tutto il tasto, LED escluso. Premuto: il corpo rientra verso lo zoccolo e si accorcia
static void drawH(int x, int y, int len, int h, bool down, uint16_t bg, const char* label, const PvFont& f) {
  const int T = width(len), bl = baseH(len), L = capLen(len, down), x0 = x + bl, y0 = y + (h - T) / 2;
  const int cut = T / 9 < 2 ? 2 : T / 9, bev = T / 14 < 2 ? 2 : T / 14;
  fillRect(x - 1, y - 1, len + 2, h + 2, bg);
  for (int i = 0; i < L; ++i) {
    const int a = cut - i, b = cut - (L - 1 - i), inset = a > b ? (a > 0 ? a : 0) : (b > 0 ? b : 0);
    for (int j = inset; j < T - inset; ++j) {
      const int dl = i, dr = L - 1 - i, dt = j - inset, db = T - 1 - inset - j;
      int m = dt; uint16_t c = KR_TOP_EDGE;                  // il lato piu' vicino decide il colore, come sul tasto verde
      if (dl < m) { m = dl; c = KR_LEFT_EDGE; }
      if (dr < m) { m = dr; c = KR_RIGHT_EDGE; }
      if (db < m) { m = db; c = KR_BOTTOM_EDGE; }
      put(x0 + i, y0 + j, m < bev ? c : KR_BODY);
    }
  }
  dirty(x0, y0, L, T);
  idle();
  const int gx = x0 + L * 42 / 100;
  fillRect(gx, y0 + bev, 1, T - 2 * bev, KR_GROOVE);         // la riga che divide il corpo
  fillRect(gx + 1, y0 + bev, 1, T - 2 * bev, KR_GROOVE_HI);
  fillRect(x, y0, bl, T, K_BASE);                            // lo zoccolo, senza finestrella come sul tasto verde
  text((gx + 2 + x0 + L) / 2, y0 + (T - f.h) / 2, label, f, rgb(0xFF, 0xFF, 0xFF), AL_CENTER);
}

}  // namespace pvkey

// pv_gfx.h - Grafica 2D minimale su framebuffer RGB565, indipendente da Arduino / ESP-IDF.
//
// Il pannello fisico e' verticale (480x800). L'interfaccia del synth e' orizzontale (800x480):
// tutte le primitive lavorano in coordinate LOGICHE (800x480) e la rotazione avviene al momento
// della scrittura nel framebuffer fisico. PV_ROT: 1 = pannello ruotato 90 gradi in senso orario,
// 3 = antiorario. Le primitive segnano le righe fisiche "sporche"; flush() le manda al pannello
// tramite la funzione registrata con setFlush().
//
// Per non disturbare l'audio (la memoria PSRAM e la cache sono condivise) il disegno e l'invio al pannello fanno il minimo
// traffico possibile: (1) le primitive scrivono nell'ordine in cui i pixel stanno in memoria (righe fisiche contigue), non a
// salti di una riga intera; (2) si ricordano fino a 8 rettangoli sporchi, e ognuno viene inviato da solo, con le colonne
// allargate a multipli di 32 pixel (64 byte, una linea di cache), invece di mandare sempre l'intera larghezza dello schermo.
#pragma once
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "pv_font.h"

#ifndef PV_ROT
#define PV_ROT 1
#endif

namespace pvg {

static const int PW = 480, PH = 800;   // pannello fisico
static const int LW = 800, LH = 480;   // spazio logico dell'interfaccia

typedef void (*FlushFn)(int x0, int y0, int x1, int y1);   // rettangolo fisico [x0,x1) x [y0,y1); x multipli di 32

static uint16_t* fb = nullptr;             // PW*PH, RGB565 nativo
static FlushFn flushFn = nullptr;
struct DRect { int x0, y0, x1, y1; };                 // rettangolo fisico, estremi esclusivi
static DRect drects[8];
static int nDrects = 0;
static long flushedPixels = 0;                         // pixel inviati al pannello dall'ultimo azzeramento (solo per misure)

static constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

static inline void toPhys(int lx, int ly, int& px, int& py) {
#if PV_ROT == 1
  px = ly;            py = (PH - 1) - lx;
#else
  px = (PW - 1) - ly; py = lx;
#endif
}
static inline void toLogical(int px, int py, int& lx, int& ly) {
#if PV_ROT == 1
  ly = px;            lx = (PH - 1) - py;
#else
  ly = (PW - 1) - px; lx = py;
#endif
}

static inline void init(uint16_t* buffer, FlushFn fn) { fb = buffer; flushFn = fn; nDrects = 0; flushedPixels = 0; }

static inline bool rectsTouch(const DRect& a, const DRect& b) {              // si toccano o si sovrappongono (con un po' di margine)
  const int m = 8;
  return a.x0 <= b.x1 + m && b.x0 <= a.x1 + m && a.y0 <= b.y1 + m && b.y0 <= a.y1 + m;
}
static inline void unite(DRect& a, const DRect& b) {
  if (b.x0 < a.x0) a.x0 = b.x0;
  if (b.y0 < a.y0) a.y0 = b.y0;
  if (b.x1 > a.x1) a.x1 = b.x1;
  if (b.y1 > a.y1) a.y1 = b.y1;
}

// aggiunge un rettangolo fisico agli sporchi (allarga le colonne a multipli di 32 pixel)
static inline void addDirtyPhys(int x0, int y0, int x1, int y1) {
  if (x0 < 0) x0 = 0;
  if (y0 < 0) y0 = 0;
  if (x1 > PW) x1 = PW;
  if (y1 > PH) y1 = PH;
  if (x1 <= x0 || y1 <= y0) return;
  x0 &= ~31;
  x1 = (x1 + 31) & ~31;
  if (x1 > PW) x1 = PW;
  DRect r = {x0, y0, x1, y1};
  int found = -1;
  for (int i = 0; i < nDrects; ++i) if (rectsTouch(drects[i], r)) { found = i; break; }
  if (found < 0) {
    if (nDrects < 8) { drects[nDrects++] = r; return; }
    for (int i = 1; i < nDrects; ++i) unite(drects[0], drects[i]);    // pieno: si unisce tutto
    unite(drects[0], r);
    nDrects = 1;
    return;
  }
  unite(drects[found], r);
  bool merged = true;                                                  // l'unione puo' aver raggiunto altri rettangoli
  while (merged) {
    merged = false;
    for (int j = 0; j < nDrects; ++j) {
      if (j == found || !rectsTouch(drects[found], drects[j])) continue;
      unite(drects[found], drects[j]);
      drects[j] = drects[nDrects - 1];
      if (found == nDrects - 1) found = j;
      --nDrects;
      merged = true;
      break;
    }
  }
}

// Segna come sporco il rettangolo logico (x,y,w,h)
static inline void dirty(int x, int y, int w, int h) {
  if (x < 0) { w += x; x = 0; }
  if (y < 0) { h += y; y = 0; }
  if (x + w > LW) w = LW - x;
  if (y + h > LH) h = LH - y;
  if (w <= 0 || h <= 0) return;
#if PV_ROT == 1
  addDirtyPhys(y, (PH - (x + w)), y + h, (PH - x));
#else
  addDirtyPhys((PW - (y + h)), x, (PW - y), x + w);
#endif
}

static bool paused = false;                           // diagnostica: gli aggiornamenti non vanno al pannello (lo schermo resta com'e')
static inline void setPaused(bool p) { paused = p; }

static inline void flush() {
  if (paused) { nDrects = 0; return; }
  if (flushFn) {
    for (int i = 0; i < nDrects; ++i) {
      flushedPixels += (long)(drects[i].x1 - drects[i].x0) * (drects[i].y1 - drects[i].y0);
      flushFn(drects[i].x0, drects[i].y0, drects[i].x1, drects[i].y1);
    }
  }
  nDrects = 0;
}
static inline void flushAll() { nDrects = 0; addDirtyPhys(0, 0, PW, PH); flush(); }

// Chiamata dalle primitive e dall'invio al pannello: un ridisegno a tutto schermo dura a lungo e non deve fermare il tempo della musica
// (sequencer e MIDI stanno nello stesso task del disegno). La funzione registrata deve costare poco e NON deve disegnare.
typedef void (*IdleFn)();
static IdleFn idleFn = nullptr;
static inline void setIdle(IdleFn f) { idleFn = f; }
static inline void idle() { if (idleFn) idleFn(); }

// ---- pixel ----
static inline uint16_t get(int lx, int ly) {
  int px, py; toPhys(lx, ly, px, py);
  return fb[py * PW + px];
}
static inline void put(int lx, int ly, uint16_t c) {
  if ((unsigned)lx >= (unsigned)LW || (unsigned)ly >= (unsigned)LH) return;
  int px, py; toPhys(lx, ly, px, py);
  fb[py * PW + px] = c;
}
// fusione alpha 0..255 di fg su bg
static inline uint16_t blend(uint16_t bg, uint16_t fg, int a) {
  if (a <= 0) return bg;
  if (a >= 255) return fg;
  uint32_t b = ((uint32_t)bg | ((uint32_t)bg << 16)) & 0x07E0F81Fu;
  uint32_t f = ((uint32_t)fg | ((uint32_t)fg << 16)) & 0x07E0F81Fu;
  uint32_t a5 = (uint32_t)(a + 4) >> 3;               // 0..32
  uint32_t r = (((f - b) * a5 >> 5) + b) & 0x07E0F81Fu;
  return (uint16_t)(r | (r >> 16));
}
static inline void putA(int lx, int ly, uint16_t c, int a) {
  if ((unsigned)lx >= (unsigned)LW || (unsigned)ly >= (unsigned)LH) return;
  int px, py; toPhys(lx, ly, px, py);
  uint16_t* p = &fb[py * PW + px];
  *p = blend(*p, c, a);
}

// ---- rettangoli ----
static void fillRect(int x, int y, int w, int h, uint16_t c) {
  if (x < 0) { w += x; x = 0; }
  if (y < 0) { h += y; y = 0; }
  if (x + w > LW) w = LW - x;
  if (y + h > LH) h = LH - y;
  if (w <= 0 || h <= 0) return;
  // rettangolo fisico equivalente: riempie per righe fisiche contigue
  int px0, py0, px1, py1;
  toPhys(x, y, px0, py0);
  toPhys(x + w - 1, y + h - 1, px1, py1);
  if (px0 > px1) { int t = px0; px0 = px1; px1 = t; }
  if (py0 > py1) { int t = py0; py0 = py1; py1 = t; }
  for (int py = py0; py <= py1; ++py) {
    uint16_t* row = &fb[py * PW];
    for (int px = px0; px <= px1; ++px) row[px] = c;
  }
  dirty(x, y, w, h);
  idle();
}

// Cerchio pieno con bordi anti-alias (centro in coordinate float)
static void fillCircle(float cx, float cy, float r, uint16_t c) {
  int x0 = (int)floorf(cx - r - 1), x1 = (int)ceilf(cx + r + 1);
  int y0 = (int)floorf(cy - r - 1), y1 = (int)ceilf(cy + r + 1);
  for (int x = x0; x <= x1; ++x)
    for (int y = y0; y <= y1; ++y) {
      float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
      float cov = r - sqrtf(dx * dx + dy * dy) + 0.5f;
      if (cov > 0.f) putA(x, y, c, cov >= 1.f ? 255 : (int)(cov * 255.f));
    }
  dirty(x0, y0, x1 - x0 + 1, y1 - y0 + 1);
  idle();
}

// Anello (bordo) di spessore t
static void ringCircle(float cx, float cy, float r, float t, uint16_t c) {
  int x0 = (int)floorf(cx - r - t), x1 = (int)ceilf(cx + r + t);
  int y0 = (int)floorf(cy - r - t), y1 = (int)ceilf(cy + r + t);
  for (int x = x0; x <= x1; ++x)
    for (int y = y0; y <= y1; ++y) {
      float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
      float d = fabsf(sqrtf(dx * dx + dy * dy) - r);
      float cov = t * 0.5f - d + 0.5f;
      if (cov > 0.f) putA(x, y, c, cov >= 1.f ? 255 : (int)(cov * 255.f));
    }
  dirty(x0, y0, x1 - x0 + 1, y1 - y0 + 1);
  idle();
}

// Segmento con spessore t (estremi arrotondati), anti-alias
static void line(float ax, float ay, float bx, float by, float t, uint16_t c) {
  float minx = fminf(ax, bx) - t - 1, maxx = fmaxf(ax, bx) + t + 1;
  float miny = fminf(ay, by) - t - 1, maxy = fmaxf(ay, by) + t + 1;
  float vx = bx - ax, vy = by - ay;
  float len2 = vx * vx + vy * vy;
  for (int x = (int)floorf(minx); x <= (int)ceilf(maxx); ++x)
    for (int y = (int)floorf(miny); y <= (int)ceilf(maxy); ++y) {
      float px = x + 0.5f - ax, py = y + 0.5f - ay;
      float u = len2 > 0.f ? (px * vx + py * vy) / len2 : 0.f;
      u = u < 0.f ? 0.f : (u > 1.f ? 1.f : u);
      float dx = px - u * vx, dy = py - u * vy;
      float cov = t * 0.5f - sqrtf(dx * dx + dy * dy) + 0.5f;
      if (cov > 0.f) putA(x, y, c, cov >= 1.f ? 255 : (int)(cov * 255.f));
    }
  dirty((int)floorf(minx), (int)floorf(miny), (int)(maxx - minx) + 2, (int)(maxy - miny) + 2);
  idle();
}

// Distanza con segno da un rettangolo arrotondato (negativa dentro)
static inline float rrDist(float px, float py, float x, float y, float w, float h, float r) {
  float cx = x + w * 0.5f, cy = y + h * 0.5f;
  float qx = fabsf(px - cx) - (w * 0.5f - r);
  float qy = fabsf(py - cy) - (h * 0.5f - r);
  float ox = qx > 0.f ? qx : 0.f, oy = qy > 0.f ? qy : 0.f;
  float inside = fmaxf(qx, qy); if (inside > 0.f) inside = 0.f;
  return sqrtf(ox * ox + oy * oy) + inside - r;
}
// Copertura (0..255) del pixel (xx,yy) nel rettangolo arrotondato
static inline int rrAlpha(int xx, int yy, int x, int y, int w, int h, float r, float t) {
  const float d = rrDist(xx + 0.5f, yy + 0.5f, (float)x, (float)y, (float)w, (float)h, r);
  const float cov = (t <= 0.f) ? (0.5f - d) : (t * 0.5f - fabsf(d + t * 0.5f) + 0.5f);
  return cov <= 0.f ? 0 : (cov >= 1.f ? 255 : (int)(cov * 255.f));
}
// Rettangolo arrotondato: pieno (t <= 0) oppure solo bordo di spessore t. La distanza si calcola solo dove serve: gli angoli pixel per pixel, i lati una volta
// sola (lungo un lato dritto la copertura non cambia), l'interno e' pieno o vuoto. Il risultato e' identico al calcolo su ogni pixel, che su un tasto largo
// come lo schermo costava decine di migliaia di radici quadrate e fermava il task di controllo.
static void roundRect(int x, int y, int w, int h, float r, float t, uint16_t c) {
  const int M = (int)ceilf(fmaxf(r, t));                               // oltre M pixel dal bordo si e' nella parte dritta
  const int ix0 = x + M, ix1 = x + w - M, iy0 = y + M, iy1 = y + h - M;
  static const int MAXM = 31;
  if (M > MAXM || ix1 <= ix0 || iy1 <= iy0) {                          // forma piccola o molto tonda: niente parti dritte, pixel per pixel
    for (int xx = x - 1; xx <= x + w; ++xx)
      for (int yy = y - 1; yy <= y + h; ++yy) putA(xx, yy, c, rrAlpha(xx, yy, x, y, w, h, r, t));
  } else {
    uint8_t top[MAXM + 1], bot[MAXM + 1];                              // copertura delle righe dei lati sopra e sotto (uguale per tutte le colonne centrali)
    for (int k = 0; k <= M; ++k) { top[k] = (uint8_t)rrAlpha(ix0, y - 1 + k, x, y, w, h, r, t); bot[k] = (uint8_t)rrAlpha(ix0, iy1 + k, x, y, w, h, r, t); }
    for (int xx = x - 1; xx <= x + w; ++xx) {                          // per colonne logiche: sono righe fisiche contigue, l'ordine dei pixel in memoria
      if (xx < ix0 || xx >= ix1) {                                     // colonne dei due lati verticali, con gli angoli
        for (int yy = y - 1; yy < iy0; ++yy) putA(xx, yy, c, rrAlpha(xx, yy, x, y, w, h, r, t));
        const int a = rrAlpha(xx, iy0, x, y, w, h, r, t);
        if (a) for (int yy = iy0; yy < iy1; ++yy) putA(xx, yy, c, a);
        for (int yy = iy1; yy <= y + h; ++yy) putA(xx, yy, c, rrAlpha(xx, yy, x, y, w, h, r, t));
      } else {
        for (int k = 0; k <= M; ++k) if (top[k]) putA(xx, y - 1 + k, c, top[k]);
        if (t <= 0.f) for (int yy = iy0; yy < iy1; ++yy) put(xx, yy, c);   // interno: pieno, oppure vuoto se e' solo il bordo
        for (int k = 0; k <= M; ++k) if (bot[k]) putA(xx, iy1 + k, c, bot[k]);
      }
    }
  }
  dirty(x - 1, y - 1, w + 2, h + 2);
  idle();
}

// ---- testo ----
enum Align { AL_LEFT = 0, AL_CENTER = 1, AL_RIGHT = 2 };
static inline int textWidth(const PvFont& f, const char* s) { return (int)strlen(s) * f.w; }

static void text(int x, int y, const char* s, const PvFont& f, uint16_t c, Align al = AL_LEFT) {
  int wpx = textWidth(f, s);
  if (al == AL_CENTER) x -= wpx / 2;
  else if (al == AL_RIGHT) x -= wpx;
  int cx = x;
  for (const char* p = s; *p; ++p, cx += f.w) {
    int ch = (unsigned char)*p;
    if (ch < 32 || ch > 126) continue;
    const uint8_t* g = f.data + (size_t)(ch - 32) * f.w * f.h;
    for (int gx = 0; gx < f.w; ++gx)
      for (int gy = 0; gy < f.h; ++gy) {
        uint8_t a = g[gy * f.w + gx];
        if (a) putA(cx + gx, y + gy, c, a);
      }
  }
  dirty(x, y, wpx, f.h);
  idle();
}

}  // namespace pvg

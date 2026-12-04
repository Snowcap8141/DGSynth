// pv_meter.h - VU meter stereo della pagina METERS: strumenti a lancetta retroilluminati oppure barre a LED (si sceglie da SETTINGS).
//
// Il task audio (core 1) scrive il livello di ogni blocco in un anello (push); l'interfaccia (core 0) lo legge circa 33 volte al secondo. Il disegno aggiorna solo la zona
// della lancetta o i LED che cambiano: il quadrante si calcola una volta sola e si tiene in PSRAM, cosi' il traffico verso la memoria resta minimo e non disturba l'audio.
// Indipendente dall'hardware: si prova su PC.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "pv_gfx.h"
#if defined(ARDUINO)
  #include "esp_heap_caps.h"
#endif

// Livello che porta la lancetta a 0 VU, in dBFS di valore efficace: e' la taratura dello strumento
#ifndef PV_VU_REF_DB
#define PV_VU_REF_DB -14.f
#endif

namespace pvmeter {

enum Style { STYLE_ANALOG = 0, STYLE_LED = 1 };     // (ANALOG e LED sono gia' macro di Arduino)

// ---- lato audio ----
static const int RING = 64;                          // 64 blocchi da 64 campioni: 85 ms a 48 kHz
struct BlockLevel { float power[2], peak[2]; };
static BlockLevel ring[RING];
static uint32_t head = 0;                            // blocchi scritti in tutto (lo scrive solo il task audio)

// Chiamata dal task audio a ogni blocco: sempre in linea, niente chiamate al codice in flash. gain = il volume piu' alto tra le due uscite.
static inline __attribute__((always_inline)) void push(const float* L, const float* R, int n, float gain) {
  float pL = 0.f, pR = 0.f, sL = 0.f, sR = 0.f;
  for (int i = 0; i < n; ++i) {
    const float l = L[i], r = R[i], al = fabsf(l), ar = fabsf(r);
    sL += l * l; sR += r * r;
    if (al > pL) pL = al;
    if (ar > pR) pR = ar;
  }
  const uint32_t h = head;
  BlockLevel& b = ring[h & (RING - 1)];
  const float g2 = gain * gain, inv = 1.f / (float)n;
  b.power[0] = sL * inv * g2; b.power[1] = sR * inv * g2;
  b.peak[0] = pL * gain;      b.peak[1] = pR * gain;
  __atomic_store_n(&head, h + 1, __ATOMIC_RELEASE);
}

// ---- lato interfaccia: lettura dei blocchi nuovi e movimento degli strumenti ----
static uint32_t tail = 0;
struct Levels { float rms[2], peak[2]; int n; };
static inline void readLevels(Levels& lv) {
  const uint32_t h = __atomic_load_n(&head, __ATOMIC_ACQUIRE);
  if (h - tail > (uint32_t)RING) tail = h - RING;
  float pw[2] = {0.f, 0.f};
  lv.peak[0] = lv.peak[1] = 0.f; lv.n = 0;
  for (; tail != h; ++tail, ++lv.n) {
    const BlockLevel& b = ring[tail & (RING - 1)];
    for (int c = 0; c < 2; ++c) { pw[c] += b.power[c]; if (b.peak[c] > lv.peak[c]) lv.peak[c] = b.peak[c]; }
  }
  for (int c = 0; c < 2; ++c) lv.rms[c] = lv.n ? sqrtf(pw[c] / (float)lv.n) : 0.f;
}

struct Channel { float v1 = 0.f, v2 = 0.f, led = -120.f, hold = -120.f; uint32_t holdAt = 0; };
static Channel chn[2];
static const float VU_TAU_MS = 55.f;                 // due poli in cascata: la lancetta arriva a 0 VU in circa 300 ms, come uno strumento VU vero, senza scatti
static const float LED_FALL_DB_PER_MS = 0.030f;      // discesa dei LED: 30 dB al secondo
static const uint32_t LED_HOLD_MS = 1200;            // il LED del picco resta fermo per questo tempo

// Posizione della lancetta 0..1: la scala di uno strumento VU e' lineare in tensione, da -20 a +3 VU
static inline float vuPos(float amp) {
  static const float REF = powf(10.f, PV_VU_REF_DB / 20.f);
  const float p = (amp / REF - 0.1f) / (1.41254f - 0.1f);
  return p < 0.f ? 0.f : (p > 1.f ? 1.f : p);
}
static inline float posOfVu(float db) { const float p = (powf(10.f, db / 20.f) - 0.1f) / (1.41254f - 0.1f); return p < 0.f ? 0.f : (p > 1.f ? 1.f : p); }
static inline void updateVu(Channel& c, float rms, float dtMs) {
  const float k = 1.f - expf(-dtMs / VU_TAU_MS);
  c.v1 += (rms - c.v1) * k;
  c.v2 += (c.v1 - c.v2) * k;
}
static inline void updateLed(Channel& c, float peak, float dtMs, uint32_t nowMs) {
  const float db = peak > 1e-5f ? 20.f * log10f(peak) : -120.f;
  c.led -= dtMs * LED_FALL_DB_PER_MS;
  if (db > c.led) c.led = db;
  if (c.led < -120.f) c.led = -120.f;
  if (db >= c.hold) { c.hold = db; c.holdAt = nowMs; }
  else if (nowMs - c.holdAt > LED_HOLD_MS) { c.hold -= dtMs * LED_FALL_DB_PER_MS; if (c.hold < c.led) c.hold = c.led; }
}

// ---- disegno ----
using namespace pvg;
static constexpr float PI_F = 3.14159265f;
static const int AREA_Y = 54, AREA_H = 232;          // la pagina riserva questa fascia agli strumenti

// Strumenti a lancetta
static const int A_W = 384, A_H = AREA_H, A_XL = 8, A_XR = 408, A_INSET = 7;
static const int A_PIVOT_Y = AREA_Y + 260, A_BAND_Y = AREA_Y + 186;    // il perno sta sotto il quadrante, nascosto come negli strumenti veri
static const float A_R = 208.f, A_HALF_DEG = 45.f;
static uint16_t* faceBuf = nullptr;                  // copia del quadrante (per colonne logiche: l'ordine dei pixel in memoria)
static float lastPos[2] = {-1.f, -1.f};
static inline int aX(int ch) { return ch ? A_XR : A_XL; }
static inline float aAng(float pos) { return (-A_HALF_DEG + 2.f * A_HALF_DEG * pos) * PI_F / 180.f; }

static inline void scaleArc(int cx, float p0, float p1, float r, float t, uint16_t c) {
  const int steps = 1 + (int)((p1 - p0) * 40.f);
  for (int i = 0; i < steps; ++i) {
    const float a0 = aAng(p0 + (p1 - p0) * (float)i / (float)steps), a1 = aAng(p0 + (p1 - p0) * (float)(i + 1) / (float)steps);
    line((float)cx + sinf(a0) * r, (float)A_PIVOT_Y - cosf(a0) * r, (float)cx + sinf(a1) * r, (float)A_PIVOT_Y - cosf(a1) * r, t, c);
  }
}
static void drawFace(int x0) {
  const int cx = x0 + A_W / 2;
  roundRect(x0, AREA_Y, A_W, A_H, 10, 0, rgb(0x1C, 0x1C, 0x1C));
  roundRect(x0, AREA_Y, A_W, A_H, 10, 1.6f, rgb(0x6A, 0x6A, 0x6A));
  const int ix = x0 + A_INSET, iy = AREA_Y + A_INSET, iw = A_W - 2 * A_INSET, ih = A_H - 2 * A_INSET;
  // fondo illuminato da dietro: piu' chiaro al centro, ambra scuro verso i bordi
  const float gx = (float)ix + (float)iw * 0.5f, gy = (float)iy + (float)ih * 0.52f, sx = (float)iw * 0.5f, sy = (float)ih * 0.5f;
  for (int xx = ix; xx < ix + iw; ++xx) {
    for (int yy = iy; yy < iy + ih; ++yy) {
      const int a = rrAlpha(xx, yy, ix, iy, iw, ih, 6.f, 0.f);
      if (!a) continue;
      const float nx = ((float)xx - gx) / sx, ny = ((float)yy - gy) / sy;
      static const int8_t BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};   // retinatura: con i 16 bit del display una sfumatura farebbe degli anelli
      float g = 1.f - 0.62f * (nx * nx + ny * ny) + ((float)BAYER[yy & 3][xx & 3] - 7.5f) * 0.0065f;
      g = g < 0.f ? 0.f : (g > 1.f ? 1.f : g);
      putA(xx, yy, rgb((uint8_t)(0x8E + (0xFF - 0x8E) * g), (uint8_t)(0x52 + (0xE2 - 0x52) * g), (uint8_t)(0x12 + (0x9C - 0x12) * g)), a);
    }
    idle();
  }
  dirty(ix, iy, iw, ih);
  // scala: nero fino a 0 VU, rosso oltre
  const uint16_t INK = rgb(0x24, 0x18, 0x08), REDINK = rgb(0xB8, 0x14, 0x0C);
  const float p0 = posOfVu(0.f);
  scaleArc(cx, 0.f, p0, A_R, 2.0f, INK);
  scaleArc(cx, p0, 1.f, A_R + 2.f, 6.0f, REDINK);
  static const struct { float db; const char* txt; } MARKS[] = {
    {-20.f, "-20"}, {-10.f, "-10"}, {-7.f, "-7"}, {-5.f, "-5"}, {-3.f, "-3"}, {-1.f, nullptr}, {0.f, "0"}, {1.f, "+1"}, {2.f, "+2"}, {3.f, "+3"},
  };
  for (const auto& m : MARKS) {
    const float a = aAng(posOfVu(m.db)), s = sinf(a), c = cosf(a);
    const uint16_t col = m.db > 0.f ? REDINK : INK;
    line((float)cx + s * (A_R + 1.f), (float)A_PIVOT_Y - c * (A_R + 1.f), (float)cx + s * (A_R + 11.f), (float)A_PIVOT_Y - c * (A_R + 11.f), 2.f, col);
    if (m.txt) text((int)((float)cx + s * (A_R + 23.f)), (int)((float)A_PIVOT_Y - c * (A_R + 23.f)) - pv_font_small.h / 2, m.txt, pv_font_small, col, AL_CENTER);
  }
  text(cx, AREA_Y + 132, "VU", pv_font_big, INK, AL_CENTER);
  roundRect(ix, A_BAND_Y, iw, AREA_Y + A_H - A_INSET - A_BAND_Y, 6, 0, rgb(0x14, 0x14, 0x14));   // la fascia nera copre il perno e la base della lancetta
}
static void restoreRect(int x0, int bx0, int by0, int bx1, int by1) {     // ricopia il quadrante nel rettangolo [bx0,bx1) x [by0,by1)
  if (bx0 < x0) bx0 = x0;
  if (bx1 > x0 + A_W) bx1 = x0 + A_W;
  if (by0 < AREA_Y) by0 = AREA_Y;
  if (by1 > AREA_Y + A_H) by1 = AREA_Y + A_H;
  for (int xx = bx0; xx < bx1; ++xx) {
    const uint16_t* col = faceBuf + (size_t)(xx - x0) * A_H;
    for (int yy = by0; yy < by1; ++yy) put(xx, yy, col[yy - AREA_Y]);
  }
  if (bx1 > bx0 && by1 > by0) dirty(bx0, by0, bx1 - bx0, by1 - by0);
  idle();
}
struct NeedleEnds { float ax, ay, bx, by; };
static inline NeedleEnds needleEnds(int ch, float pos) {
  const float a = aAng(pos), s = sinf(a), c = cosf(a), r0 = (float)(A_PIVOT_Y - A_BAND_Y) / c, r1 = A_R + 12.f, cx = (float)(aX(ch) + A_W / 2);
  return {cx + s * r0, (float)A_PIVOT_Y - c * r0, cx + s * r1, (float)A_PIVOT_Y - c * r1};
}
static inline void eraseNeedle(int ch, float pos) {
  const NeedleEnds e = needleEnds(ch, pos);
  const int m = 4;
  restoreRect(aX(ch), (int)floorf(fminf(e.ax, e.bx)) - m, (int)floorf(fminf(e.ay, e.by)) - m, (int)ceilf(fmaxf(e.ax, e.bx)) + m + 1, (int)ceilf(fmaxf(e.ay, e.by)) + m + 1);
}
static inline void drawNeedle(int ch, float pos) {
  const NeedleEnds e = needleEnds(ch, pos);
  line(e.ax, e.ay, e.bx, e.by, 2.4f, rgb(0x10, 0x10, 0x10));
}
static bool drawAnalog() {
  if (!faceBuf) {
    const size_t bytes = (size_t)A_W * A_H * sizeof(uint16_t);
#if defined(ARDUINO)
    faceBuf = (uint16_t*)heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM);
#else
    faceBuf = (uint16_t*)malloc(bytes);
#endif
    if (!faceBuf) return false;                      // senza memoria restano i LED, che non ne chiedono
    drawFace(A_XL);
    for (int x = 0; x < A_W; ++x) for (int y = 0; y < A_H; ++y) faceBuf[(size_t)x * A_H + y] = get(A_XL + x, AREA_Y + y);
  }
  for (int ch = 0; ch < 2; ++ch) {
    restoreRect(aX(ch), aX(ch), AREA_Y, aX(ch) + A_W, AREA_Y + A_H);
    text(aX(ch) + A_W / 2, A_BAND_Y + 12, ch ? "RIGHT" : "LEFT", pv_font_big, rgb(0xFF, 0xB0, 0x20), AL_CENTER);
    lastPos[ch] = vuPos(chn[ch].v2);
    drawNeedle(ch, lastPos[ch]);
  }
  return true;
}

// Barre a LED: da -48 a 0 dBFS
static const int L_N = 38, L_X0 = 44, L_SEGW = 18, L_PITCH = 19, L_BARH = 66;
static const int L_Y[2] = {AREA_Y + 18, AREA_Y + 148};
static bool ledShown[2][L_N];
static inline float segDb(int i) { return -48.f + 48.f * (float)(i + 1) / (float)L_N; }
static inline int segOfDb(float db) {                // quanti LED sono accesi con questo livello
  const int n = (int)floorf((db + 48.f) * (float)L_N / 48.f);
  return n < 0 ? 0 : (n > L_N ? L_N : n);
}
static inline void drawSeg(int ch, int i, bool on) {
  const float d = segDb(i);
  uint16_t c;
  if (d > -3.01f) c = on ? rgb(0xFF, 0x2C, 0x1C) : rgb(0x3A, 0x0C, 0x08);
  else if (d > -12.01f) c = on ? rgb(0xFF, 0xC4, 0x20) : rgb(0x38, 0x2A, 0x08);
  else c = on ? rgb(0x30, 0xE6, 0x50) : rgb(0x0A, 0x32, 0x12);
  fillRect(L_X0 + i * L_PITCH, L_Y[ch], L_SEGW, L_BARH, c);
  ledShown[ch][i] = on;
}
static void drawLedPage() {
  roundRect(8, AREA_Y, 784, AREA_H, 10, 0, rgb(0x0C, 0x0C, 0x0C));
  roundRect(8, AREA_Y, 784, AREA_H, 10, 1.6f, rgb(0x6A, 0x6A, 0x6A));
  for (int ch = 0; ch < 2; ++ch) {
    text(26, L_Y[ch] + (L_BARH - pv_font_big.h) / 2, ch ? "R" : "L", pv_font_big, rgb(0xFF, 0xB0, 0x20), AL_CENTER);
    for (int i = 0; i < L_N; ++i) drawSeg(ch, i, false);
  }
  static const int DB[] = {-48, -36, -24, -18, -12, -6, -3, 0};
  const int yt = L_Y[0] + L_BARH + (L_Y[1] - L_Y[0] - L_BARH - pv_font_small.h) / 2;
  for (int db : DB) {
    char b[8]; snprintf(b, sizeof b, "%d", db);
    const int x = L_X0 + (db + 48) * L_N * L_PITCH / 48 - (L_PITCH - L_SEGW);
    const int xx = db == -48 ? L_X0 + pv_font_small.w : x;
    text(xx, yt, b, pv_font_small, db >= -3 ? rgb(0xFF, 0x60, 0x50) : rgb(0xC0, 0xC0, 0xC0), db == 0 ? AL_RIGHT : AL_CENTER);
  }
}

// ---- pagina ----
static Style shownStyle = STYLE_ANALOG;
static uint32_t lastMs = 0;
static void drawPage(int style) {
  tail = __atomic_load_n(&head, __ATOMIC_ACQUIRE);   // si parte dai blocchi che arrivano da ora
  lastMs = 0;
  fillRect(0, AREA_Y, LW, AREA_H, rgb(0, 0, 0));
  shownStyle = (style == STYLE_ANALOG && drawAnalog()) ? STYLE_ANALOG : STYLE_LED;
  if (shownStyle == STYLE_LED) drawLedPage();
}
// Un quadro: legge il livello e aggiorna solo cio' che si e' mosso
static void frame(uint32_t nowMs) {
  const float dt = lastMs ? (float)(nowMs - lastMs) : 30.f;
  lastMs = nowMs;
  Levels lv;
  readLevels(lv);
  if (shownStyle == STYLE_ANALOG) {
    for (int ch = 0; ch < 2; ++ch) {
      updateVu(chn[ch], lv.rms[ch], dt);
      const float pos = vuPos(chn[ch].v2);
      if (fabsf(pos - lastPos[ch]) < 0.001f && (pos > 0.f || lastPos[ch] == 0.f)) continue;   // meno di mezzo pixel sulla punta: niente da ridisegnare (ma a riposo si torna esattamente a zero)
      eraseNeedle(ch, lastPos[ch]);
      lastPos[ch] = pos;
      drawNeedle(ch, pos);
    }
  } else {
    for (int ch = 0; ch < 2; ++ch) {
      updateLed(chn[ch], lv.peak[ch], dt, nowMs);
      const int lit = segOfDb(chn[ch].led), hold = segOfDb(chn[ch].hold) - 1;
      for (int i = 0; i < L_N; ++i) {
        const bool on = i < lit || i == hold;
        if (on != ledShown[ch][i]) drawSeg(ch, i, on);
      }
    }
  }
}

}  // namespace pvmeter

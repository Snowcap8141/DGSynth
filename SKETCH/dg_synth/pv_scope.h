// pv_scope.h - Oscilloscopio: forma d'onda in tempo reale di cio' che genera il sintetizzatore. Solo per il display (non va nel pannello web).
//
// Il task audio (core 1) scrive i campioni in un anello (push); l'interfaccia (core 0) ne prende una copia circa 25 volte al secondo (render) e la prepara
// come un oscilloscopio vero: sincronismo sul fronte di salita (la forma resta ferma, non scorre), base dei tempi automatica (si vedono sempre circa
// 2-3 periodi, qualunque sia la nota) e guadagno automatico (i suoni deboli si vedono, fino a 4 volte). Indipendente dall'hardware: si prova su PC.
#pragma once
#include <stdint.h>
#include <string.h>
#include <math.h>

namespace pvscope {

static const int RING = 4096;            // anello dei campioni (potenza di 2): 85 ms a 48 kHz
static const int SNAP = 2048;            // copia analizzata: 43 ms a 48 kHz
static const int MAXW = 256;             // colonne massime
static int16_t ring[RING];
static uint32_t head = 0;                // campioni scritti in tutto (lo scrive solo il task audio)

// Chiamata dal task audio a ogni blocco: sempre in linea, niente chiamate al codice in flash. x = segnale tra -1 e 1.
static inline __attribute__((always_inline)) void push(const float* x, int n) {
  const uint32_t h = head;
  for (int i = 0; i < n; ++i) {
    float v = x[i] * 32767.f;
    v = v > 32767.f ? 32767.f : (v < -32768.f ? -32768.f : v);
    ring[(h + (uint32_t)i) & (RING - 1)] = (int16_t)v;
  }
  __atomic_store_n(&head, h + (uint32_t)n, __ATOMIC_RELEASE);
}

struct Scope {
  float lo[MAXW], hi[MAXW];              // per ogni colonna: minimo e massimo del segnale (tra -1 e 1, dopo il guadagno)
  int w = 0;                             // colonne valide
  bool silent = true;                    // niente segnale: linea piatta
  bool periodic = false;                 // periodo riconosciuto
  float period = 0.f;                    // periodo in campioni (0 se non riconosciuto)
  float win = 1024.f;                    // base dei tempi: campioni mostrati (smussata)
  float gain = 1.f;                      // guadagno automatico
  float level = 0.f;                     // picco del segnale (0..1)
};

// Copia gli ultimi n campioni (dal piu' vecchio al piu' recente). false se il task audio ha scritto troppo in fretta durante la copia.
static inline bool snapshot(int16_t* out, int n) {
  const uint32_t h1 = __atomic_load_n(&head, __ATOMIC_ACQUIRE);
  if (h1 < (uint32_t)n) { memset(out, 0, (size_t)n * sizeof(int16_t)); return true; }
  const uint32_t start = h1 - (uint32_t)n;
  for (int i = 0; i < n; ++i) out[i] = ring[(start + (uint32_t)i) & (RING - 1)];
  const uint32_t h2 = __atomic_load_n(&head, __ATOMIC_ACQUIRE);
  return (h2 - h1) <= (uint32_t)(RING - n);                  // se l'audio ha superato la parte copiata, la copia e' guasta
}

// Prepara w colonne (w <= MAXW) da n campioni s[0..n-1] (n = SNAP). Lo stato in sc (base dei tempi e guadagno) si mantiene da un quadro al successivo.
static void analyze(Scope& sc, const int16_t* s, int n, int w) {
  if (w > MAXW) w = MAXW;
  sc.w = w;
  static float f[SNAP];
  if (n > SNAP) n = SNAP;
  double sum = 0; for (int i = 0; i < n; ++i) sum += s[i];
  const float mean = (float)(sum / (n > 0 ? n : 1)) / 32768.f;
  float pk = 0.f;
  for (int i = 0; i < n; ++i) { f[i] = (float)s[i] / 32768.f - mean; const float a = fabsf(f[i]); if (a > pk) pk = a; }
  sc.level = pk;
  if (pk < 0.002f) {                                          // silenzio: linea piatta, il guadagno torna a 1
    sc.silent = true; sc.periodic = false; sc.period = 0.f; sc.gain += (1.f - sc.gain) * 0.2f;
    for (int x = 0; x < w; ++x) sc.lo[x] = sc.hi[x] = 0.f;
    return;
  }
  sc.silent = false;
  // fronti di salita (interpolati) con isteresi: la soglia e' il 10% del picco
  static float cross[64]; int nc = 0;
  const float th = 0.1f * pk;
  bool low = false;
  for (int i = 0; i < n && nc < 64; ++i) {
    if (f[i] < -th) low = true;
    else if (low && f[i] > th) {
      int j = i; while (j > 0 && f[j] > 0.f) --j;              // ultimo campione <= 0 prima del fronte
      const float d = f[j + 1] - f[j];
      cross[nc++] = (float)j + (d > 1e-9f ? (0.f - f[j]) / d : 0.f);
      low = false;
    }
  }
  // periodo: mediana degli intervalli, riconosciuto solo se sono regolari (suono periodico: una nota o un'ottava, non un accordo irregolare)
  sc.periodic = false; sc.period = 0.f;
  if (nc >= 3) {
    float d[63]; int nd = 0; for (int k = 0; k + 1 < nc; ++k) d[nd++] = cross[k + 1] - cross[k];
    for (int a = 1; a < nd; ++a) { const float v = d[a]; int b = a - 1; while (b >= 0 && d[b] > v) { d[b + 1] = d[b]; --b; } d[b + 1] = v; }   // ordinamento (pochi elementi)
    const float med = d[nd / 2];
    int good = 0; for (int k = 0; k < nd; ++k) if (fabsf(d[k] - med) < 0.2f * med) ++good;
    if (med >= 16.f && good * 4 >= nd * 3) { sc.periodic = true; sc.period = med; }
  } else if (nc == 2) {
    const float p = cross[1] - cross[0];
    if (p >= 16.f) { sc.periodic = true; sc.period = p; }
  }
  // base dei tempi: circa 2,5 periodi; senza periodo 1024 campioni (21 ms)
  float wantWin = sc.periodic ? 2.5f * sc.period : 1024.f;
  if (wantWin < 80.f) wantWin = 80.f;
  if (wantWin > 1500.f) wantWin = 1500.f;
  if (fabsf(wantWin - sc.win) > 0.4f * sc.win) sc.win = wantWin;     // salto di nota: si adegua subito
  else sc.win += (wantWin - sc.win) * 0.25f;                          // altrimenti con dolcezza (glide, vibrato)
  int L = (int)sc.win; if (L > n - 300) L = n - 300;
  // sincronismo: l'ultimo fronte che lascia spazio a tutta la finestra
  float t = (float)(n - 1 - L);
  for (int k = nc - 1; k >= 0; --k) if (cross[k] + (float)L < (float)(n - 2)) { t = cross[k]; break; }
  if (t < 0.f) t = 0.f;
  // guadagno automatico: porta il picco della finestra a circa l'85% (da 1 a 4 volte); se il picco cresce si abbassa subito
  float pw = 0.f; { const int a0 = (int)t, a1 = (int)(t + (float)L) + 1; for (int i = a0; i <= a1 && i < n; ++i) { const float a = fabsf(f[i]); if (a > pw) pw = a; } }
  float target = pw > 1e-4f ? 0.85f / pw : 4.f; if (target > 4.f) target = 4.f; if (target < 1.f) target = 1.f;
  if (target < sc.gain) sc.gain = target; else sc.gain += (target - sc.gain) * 0.15f;
  // colonne: minimo e massimo di tutti i campioni tra due colonne (con gli estremi interpolati): la traccia non ha interruzioni
  auto at = [&](float p) { if (p < 0.f) p = 0.f; if (p > (float)(n - 1)) p = (float)(n - 1); const int i = (int)p; const float fr = p - (float)i; const float a = f[i], b = f[i + 1 < n ? i + 1 : i]; return a + (b - a) * fr; };
  for (int x = 0; x < w; ++x) {
    const float p0 = t + (float)L * (float)x / (float)w, p1 = t + (float)L * (float)(x + 1) / (float)w;
    float lo = at(p0), hi = lo; const float e = at(p1); if (e < lo) lo = e; if (e > hi) hi = e;
    for (int i = (int)ceilf(p0); (float)i < p1 && i < n; ++i) { if (f[i] < lo) lo = f[i]; if (f[i] > hi) hi = f[i]; }
    lo *= sc.gain; hi *= sc.gain;
    sc.lo[x] = lo < -1.f ? -1.f : lo; sc.hi[x] = hi > 1.f ? 1.f : hi;
  }
}

// Un quadro completo: copia dell'anello e preparazione. false se la copia non e' valida (si tiene il quadro precedente).
static inline bool render(Scope& sc, int w) {
  static int16_t snap[SNAP];
  if (!snapshot(snap, SNAP)) return false;
  analyze(sc, snap, SNAP, w);
  return true;
}

}  // namespace pvscope

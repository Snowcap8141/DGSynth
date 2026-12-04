// factory_check.cpp - suona ogni preset di fabbrica con il motore e gli effetti veri e ne misura il carattere.
// Per ogni preset scrive una riga CSV: indice, nome, picco RMS (finestre da 50 ms), picco assoluto, tempo del picco, tempo al 90% del picco,
// livello a 1,2 s e a 2,7 s (dopo il rilascio) rispetto al picco, e se ci sono valori non numerici.
#include "pv_dsp.h"
#include "pv_fx.h"
#include "pv_factory.h"
#include <stdio.h>
#include <stdlib.h>
#include <vector>
#include <math.h>
#include <string.h>
#include <string>
#include <sstream>
using namespace pv;

int main(int argc, char** argv) {
  // argomenti: per ogni preset l'elenco delle note da suonare, passato come "k:n1,n2,..." (k = indice)
  std::vector<std::vector<int>> notes(pvf::COUNT);
  for (int a = 1; a < argc; ++a) { int k; char list[128]; if (sscanf(argv[a], "%d:%127s", &k, list) == 2 && k >= 0 && k < pvf::COUNT) { std::stringstream ss(list); std::string t; while (std::getline(ss, t, ',')) notes[k].push_back(atoi(t.c_str())); } }
  std::vector<float> mem(pvfx::Effects::memoryFloats(48000.f));
  const int SR = 48000, TOTAL = (int)(3.2 * SR), HOLD = (int)(1.5 * SR), WIN = SR / 20;
  for (int k = 0; k < pvf::COUNT; ++k) {
    Engine e; e.init((float)SR); pvfx::Effects fx; fx.init((float)SR, mem.data(), mem.size());
    for (int i = 0; i < pvf::NPARAMS; ++i) e.setParam((ParamId)i, pvf::TABLE[k].v[i]);
    float nrm[P_COUNT]; for (int i = 0; i < P_COUNT; ++i) nrm[i] = e.getParam((ParamId)i);
    pvfx::FxParams fxp; fxp.fromNorms(nrm);
    float b[64], L[64], R[64]; e.process(b, 64);
    std::vector<int> nn = notes[k].empty() ? std::vector<int>{60} : notes[k];
    for (int n : nn) e.noteOn((uint8_t)n, 100);
    std::vector<float> y; y.reserve(TOTAL); bool bad = false; float peak = 0;
    for (int pos = 0; pos < TOTAL; pos += 64) {
      if (pos >= HOLD && pos - 64 < HOLD) e.allNotesOff();
      e.process(b, 64); fx.process(b, L, R, 64, fxp);
      for (int i = 0; i < 64; ++i) { float m = 0.5f * (L[i] + R[i]); if (!(m == m) || fabsf(m) > 8.f) bad = true; if (fabsf(m) > peak) peak = fabsf(m); y.push_back(m); }
    }
    std::vector<double> w;                                          // RMS a finestre da 50 ms
    for (size_t i = 0; i + WIN <= y.size(); i += WIN) { double s = 0; for (int j = 0; j < WIN; ++j) s += (double)y[i + j] * y[i + j]; w.push_back(sqrt(s / WIN)); }
    double pk = 0; int ip = 0; for (size_t i = 0; i < w.size(); ++i) if (w[i] > pk) { pk = w[i]; ip = (int)i; }
    int i90 = 0; for (size_t i = 0; i < w.size(); ++i) if (w[i] >= 0.9 * pk) { i90 = (int)i; break; }
    auto at = [&](double t) { size_t i = (size_t)(t / 0.05); return i < w.size() ? w[i] : 0.0; };
    printf("%d,%s,%.5f,%.4f,%.2f,%.2f,%.4f,%.4f,%d\n", k, pvf::TABLE[k].name, pk, peak, ip * 0.05, i90 * 0.05, pk > 0 ? at(1.2) / pk : 0.0, pk > 0 ? at(2.7) / pk : 0.0, bad ? 1 : 0);
  }
  return 0;
}

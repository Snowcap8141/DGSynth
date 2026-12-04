// pv_encoder.h - Decodifica di un encoder in quadratura (A, B), indipendente da hardware.
// Tabella a stati: robusta ai rimbalzi dei contatti meccanici. Decoder::update() riceve ogni nuovo stato "buono" di A e B
// e takeDetents() restituisce gli scatti completi al task di controllo.
//
// Sampler: legge A e B a intervalli regolari (0,5 ms) e accetta un nuovo stato solo se resta uguale per due campioni di fila.
// Un encoder meccanico rimbalza per frazioni di millisecondo a ogni contatto, e con le interruzioni quei rimbalzi diventano
// centinaia di interrupt per scatto; campionando, l'antirimbalzo e' automatico e il processore non viene mai interrotto.
#pragma once
#include <stdint.h>

#ifndef PV_ENC_COUNTS_PER_DETENT
#define PV_ENC_COUNTS_PER_DETENT 4   // 4 per gli encoder tipo KY-040; 2 per quelli con mezzo ciclo a scatto
#endif

namespace pve {

struct Decoder {
  volatile int32_t acc = 0;
  uint8_t prev = 3;

  // ab: bit1 = A (CLK), bit0 = B (DT)
  inline void update(uint8_t ab) {
    static const int8_t T[16] = {0, -1, 1, 0,   1, 0, 0, -1,   -1, 0, 0, 1,   0, 1, -1, 0};
    acc += T[((prev & 3) << 2) | (ab & 3)];
    prev = ab & 3;
  }

  // scatti completi accumulati (con segno, + = senso orario per un KY-040), sottratti dall'accumulatore
  inline int takeDetents() {
    int32_t a = acc;
    int d = (int)(a / PV_ENC_COUNTS_PER_DETENT);
    acc = a - (int32_t)d * PV_ENC_COUNTS_PER_DETENT;
    return d;
  }
};

// Antirimbalzo a campionamento. Chiamare sample() a intervalli regolari (0,5 ms) con s = (A << 1) | B.
struct Sampler {
  Decoder* dec = nullptr;
  uint8_t last = 3, stable = 3;
  uint32_t rawEdges = 0;       // quante volte il campione e' cambiato rispetto al precedente (rimbalzi e disturbi inclusi)
  uint32_t accepted = 0;       // quanti cambi di stato validi: per un encoder pulito sono 4 per scatto

  void reset(uint8_t s) { s &= 3; last = stable = s; if (dec) { dec->prev = s; dec->acc = 0; } }
  inline void sample(uint8_t s) {
    s &= 3;
    if (s != last) { ++rawEdges; last = s; return; }      // appena cambiato: si aspetta che il nuovo valore resti
    if (s != stable) { if (dec) dec->update(s); stable = s; ++accepted; }
  }
};

}  // namespace pve

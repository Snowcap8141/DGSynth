// pv_ctl.h - Assegnazione dei 4 encoder aggiuntivi ("controller") ai controlli del pannello (logica pura, si prova su PC).
//
// Ogni controller e' assegnato a UN parametro del sintetizzatore (o a nessuno) e due controller non possono avere lo stesso parametro: l'elenco che si offre
// per un controller non contiene i parametri gia' presi dagli altri. Le assegnazioni sono dati di SISTEMA (NVS, spazio "dgctl"), non fanno parte dei preset.
#pragma once
#include <stdint.h>
#include <string.h>

namespace pvctl {

static const int N = 4;                    // numero di controller
static const int16_t NONE = -1;            // nessun parametro assegnato

// Un parametro e' offerto al controller k se non e' assegnato a un ALTRO controller (quello che ha adesso, invece, resta disponibile).
static inline bool available(const int16_t* assign, int k, int param) {
  if (param < 0) return true;              // "nessuno" e' sempre disponibile
  for (int j = 0; j < N; ++j) if (j != k && assign[j] == param) return false;
  return true;
}

// Elenco ordinato dei parametri assegnabili: list[0..n-1]. Posizione "idx" = indice nell'elenco; -1 = nessuno.
// Trova il parametro successivo (dir = +1) o precedente (dir = -1) a quello attuale, saltando quelli presi da altri controller, con giro completo
// che passa anche da "nessuno". Restituisce il parametro (o NONE).
static inline int16_t cycle(const int16_t* assign, int k, const int16_t* list, int n, int dir) {
  int cur = -1;                                                     // posizione attuale: -1 = nessuno
  for (int i = 0; i < n; ++i) if (list[i] == assign[k]) cur = i;
  const int total = n + 1;                                          // le posizioni sono -1, 0, 1, ... n-1
  int pos = cur;
  for (int step = 0; step < total; ++step) {
    pos += dir > 0 ? 1 : -1;
    if (pos > n - 1) pos = -1;
    if (pos < -1) pos = n - 1;
    const int16_t p = pos < 0 ? NONE : list[pos];
    if (available(assign, k, p)) return p;
  }
  return assign[k];                                                 // (non succede: "nessuno" e' sempre libero)
}

// Quanti parametri sono offerti al controller k (compreso "nessuno")
static inline int offered(const int16_t* assign, int k, const int16_t* list, int n) {
  int c = 1;
  for (int i = 0; i < n; ++i) if (available(assign, k, list[i])) ++c;
  return c;
}

// Dati letti dalla flash: valori fuori elenco o doppioni diventano NONE (il primo controller che ha il parametro lo tiene)
static inline void sanitize(int16_t* assign, const int16_t* list, int n) {
  for (int k = 0; k < N; ++k) {
    bool known = (assign[k] == NONE);
    for (int i = 0; i < n && !known; ++i) if (list[i] == assign[k]) known = true;
    if (!known) assign[k] = NONE;
    for (int j = 0; j < k; ++j) if (assign[k] != NONE && assign[j] == assign[k]) assign[k] = NONE;
  }
}

// Passo di un controller: stessa regola del pulsante principale. Manopola: 0,01 a scatto, x2 se si gira veloce (< 70 ms tra due scatti) e x4 molto veloce (< 30 ms).
static inline float knobStep(int detents, uint32_t dtMs) { const float mult = dtMs < 30 ? 4.f : (dtMs < 70 ? 2.f : 1.f); return (float)detents * 0.01f * mult; }

}  // namespace pvctl

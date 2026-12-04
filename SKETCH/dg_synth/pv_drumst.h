// pv_drumst.h - Pagina DRUM STATION (swipe in su dal pannello): batteria da suonare a mano e sequencer di batteria a 16 passi.
//
// Due viste, si passa dall'una all'altra col tasto PADS / STEPS:
//  - STEPS: griglia di 8 strumenti x 16 passi. Un tocco cambia il passo: spento -> acceso -> accento -> spento; facendo scivolare il dito si "dipinge"
//    lo stesso valore sui passi toccati. Il tocco sul nome dello strumento lo mette in MUTE.
//  - PADS: 8 grandi pad da suonare con piu' dita (piu' in basso sul pad = piu' forte). Ogni colpo fa ripartire il suono da capo, anche se quello di
//    prima suona ancora. Con REC acceso e la batteria in moto, ogni colpo si scrive nel passo piu' vicino (quantizzato).
// Tempo: e' lo stesso del sequencer del synth (SPEED). Cambiarlo qui o nel sequencer cambia tutti e due; quando suonano insieme la batteria va a passo
// con il sequencer (vedi "tempo" piu' sotto).
// Comandi: PLAY, REC, PADS/STEPS, pattern A B C D (con la batteria in moto il cambio avviene a fine giro), BEAT (carica un ritmo pronto, a giro:
// ROCK, HOUSE, HIP HOP, FUNK, DISCO, BREAK, REGGAETON, TECHNO), SWING (50..66%), LEN (16, 12, 8 passi), LINK (parte e si ferma insieme al
// sequencer del synth), CLEAR (due tocchi), EXIT. Encoder: BPM (il tempo comune); pulsante: play/stop, pressione lunga: esce.
// La batteria continua a suonare anche fuori dalla pagina. I pattern si salvano da soli nella NVS (a uscita muta, come le impostazioni).
// Suono: il kit sintetizzato di pv_drums.h (lo stesso del canale 10 dei file MIDI). Indipendente dall'hardware: si prova su PC.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "pv_gfx.h"
#include "pv_dsp.h"
#include "pv_seq.h"
#include "pv_drums.h"

namespace pvdst {
using namespace pvg;

static const int TRACKS = 8, STEPS = 16, PATTERNS = 4;
static const char* const TRACK_NAME[TRACKS] = {"KICK", "SNARE", "CLAP", "CL HAT", "OP HAT", "LO TOM", "HI TOM", "CRASH"};
static const uint8_t TRACK_NOTE[TRACKS] = {36, 38, 39, 42, 46, 43, 48, 49};                 // note General MIDI del kit di pv_drums.h
static constexpr uint16_t TRACK_COL[TRACKS] = {rgb(0xF0, 0x40, 0x30), rgb(0xFF, 0x90, 0x20), rgb(0xF0, 0xD0, 0x30), rgb(0x30, 0xD8, 0xE0),
                                               rgb(0x40, 0x90, 0xF8), rgb(0x40, 0xD8, 0x70), rgb(0xA8, 0xE8, 0x40), rgb(0xC0, 0x70, 0xF8)};
static const uint8_t VEL_ON = 100, VEL_ACC = 127;
static const int SWING_N = 5;
static const uint8_t SWING_PCT[SWING_N] = {50, 54, 58, 62, 66};                             // 50 = dritto, 66 = terzinato
static const int LEN_N = 3;
static const uint8_t LEN_OPT[LEN_N] = {16, 12, 8};
static const int BPM_MIN = 40, BPM_MAX = 250;

// ---- ritmi pronti: X = accento, x = colpo, . = niente. Righe nell'ordine delle tracce ----
struct Beat { const char* name; uint8_t bpm; const char* row[TRACKS]; };
static const Beat BEATS[] = {
  {"ROCK", 110, {"x.......x.x.....", "....X.......X...", "................", "x.x.x.x.x.x.x.x.", "..............x.", "................", "................", "X..............."}},
  {"HOUSE", 124, {"X...X...X...X...", "................", "....x.......x...", "x.x.x.x.x.x.x.x.", "..x...x...x...x.", "................", "................", "X..............."}},
  {"HIP HOP", 90, {"x......x..x.....", "....X.......X...", "................", "x.x.x.x.x.x.x.xx", "................", "................", "................", "................"}},
  {"FUNK", 102, {"x.x....x..x..x..", "....X..x.x..X...", "................", "XxxxXxxxXxxxXxx.", "...............x", "................", "................", "................"}},
  {"DISCO", 118, {"X...X...X...X...", "....x.......x...", "................", "x.x.x.x.x.x.x.x.", "..x...x...x...x.", "................", "................", "X..............."}},
  {"BREAK", 132, {"x.x.......xx....", "....X..x.x..X..x", "................", "x.x.x.x.x.x.x.x.", "................", "................", "................", "X..............."}},
  {"REGGAETON", 95, {"x...x...x...x...", "...x..x....x..x.", "................", "x.x.x.x.x.x.x.x.", "................", "..........x.....", "............x...", "................"}},
  {"TECHNO", 130, {"X...X...X...X...", "................", "....x.......x...", "xxxxxxxxxxxxxxxx", "..x...x...x...x.", "................", "................", "X..............."}},
};
static const int BEATS_N = (int)(sizeof BEATS / sizeof BEATS[0]);

// ---- geometria ----
static const int HEAD_H = 50;                                // intestazione: titolo e stato. Lo swipe in giu' parte da qui (torna al pannello)
static const int GRID_Y = 54, ROW_H = 45, GRID_H = TRACKS * ROW_H;   // 54..414
static const int NAME_W = 96, GX0 = 100, CW = 43;            // 100 + 16 x 43 = 788
static const int PAD_Y = 72, PAD_H = 170, PAD_W = 196, PAD_X0 = 4, PAD_GAP = 4;   // 2 righe da 4 pad, sotto la fila dei LED dei passi
static const int LED_Y = 56, LED_H = 12;
static const int BTN_Y = 420, BTN_H = 56, BTN_X0 = 4, BTN_P = 61, BTN_W = 58;
enum { BT_PLAY = 0, BT_REC, BT_VIEW, BT_PA, BT_PB, BT_PC, BT_PD, BT_BEAT, BT_SWING, BT_LEN, BT_LINK, BT_CLEAR, BT_EXIT, BT_N };

// ---- colori ----
static constexpr uint16_t D_BG = rgb(0, 0, 0), D_CELL = rgb(0x22, 0x22, 0x26), D_CELL2 = rgb(0x30, 0x30, 0x36), D_OUT = rgb(0x0C, 0x0C, 0x0E), D_LINE = rgb(0x48, 0x48, 0x50);
static constexpr uint16_t D_TEXT = rgb(0xE8, 0xE6, 0xDF), D_DIM = rgb(0x70, 0x70, 0x6C), D_AMBER = rgb(0xFF, 0xB0, 0x20), D_GREEN = rgb(0x30, 0xE6, 0x90), D_GREEN2 = rgb(0x14, 0x90, 0x58);
static constexpr uint16_t D_RED = rgb(0xE8, 0x38, 0x28), D_WHITE = rgb(0xFF, 0xFF, 0xFF), D_PLAYBG = rgb(0x10, 0x3A, 0x26);

// ---- stato (quello che si salva) ----
struct Store {
  uint8_t ver;
  uint8_t bpm, swing, link, mute, cur, view, spare;
  uint8_t len[PATTERNS];
  uint8_t cell[PATTERNS][TRACKS][STEPS];                     // 0 = niente, 1 = colpo, 2 = accento
};
static const uint8_t STORE_VER = 1;
static Store st;
static bool saveWanted = false;                              // da scrivere nella flash (lo fa lo sketch, a uscita muta)

// ---- stato di lavoro ----
static pvs::Sequencer* seq = nullptr;
static pv::Engine* eng = nullptr;
static const bool* langIt = nullptr;
static bool active = false, exitReq = false, running = false, recOn = false;
static int step = -1, queued = -1, beatNext = 0, lastSeqStep = -1;
static uint32_t gridUs = 0, stepFiredUs = 0, lastNowMs = 0;   // gridUs: istante (senza swing) del prossimo passo
static bool follow = false, due = false;                     // follow: i passi li da' il sequencer del synth (che sta suonando); due: passo da suonare a gridUs + swing
static bool skipOnce[TRACKS];                                // colpo dal vivo gia' suonato: il passo appena scritto non lo ripete
static uint32_t litAt[TRACKS];                               // ultimo colpo di ogni strumento (per far lampeggiare pad e nomi)
static char message[40] = "";
static uint32_t messageAt = 0, clearArmedAt = 0;
static bool clearArmed = false;
// tocco (piu' dita)
static const uint32_t REARM_MS = 120, LIFT_MS = 80;
static uint32_t btnSeen[BT_N], nameSeen[TRACKS], cellSeen[TRACKS][STEPS], noTouchSince = 0;
static bool btnDown[BT_N], nameDown[TRACKS], cellDown[TRACKS][STEPS];
// pad: quante dita ci sono sopra secondo l'ultimo rapporto nuovo del touch. Un dito in piu' = un colpo (anche sullo stesso pad, subito dopo averlo lasciato)
static uint8_t padCnt[TRACKS];
static uint32_t lastFreshMs = 0;
static const uint32_t STALE_MS = 120;                        // nessun rapporto nuovo per tanto tempo: le dita si considerano alzate (rapporto di rilascio perso)
static bool waitLift = false;                                // il dito dello swipe che ha aperto la pagina: finche' non si alza non conta
static int paintVal = -1;                                    // valore "dipinto" dal dito che scivola sulla griglia

static inline const char* T(const char* en, const char* it) { return (langIt && *langIt) ? it : en; }
static inline void setMessage(const char* m, uint32_t nowMs) { strncpy(message, m, sizeof message - 1); message[sizeof message - 1] = 0; messageAt = nowMs ? nowMs : 1; }
static inline int len() { const int l = st.len[st.cur]; return l >= 1 && l <= STEPS ? l : STEPS; }
static inline bool muted(int t) { return (st.mute >> t) & 1; }
static inline void changed() { saveWanted = true; }
static inline bool takeSave() { const bool r = saveWanted; saveWanted = false; return r; }

static void loadBeat(int p, int b) {
  const Beat& B = BEATS[b];
  for (int t = 0; t < TRACKS; ++t)
    for (int s = 0; s < STEPS; ++s) { const char c = B.row[t][s]; st.cell[p][t][s] = c == 'X' ? 2 : (c == 'x' ? 1 : 0); }
  st.len[p] = 16;
}
static void defaults() {
  memset(&st, 0, sizeof st);
  st.ver = STORE_VER; st.bpm = 110; st.swing = 0; st.link = 0; st.mute = 0; st.cur = 0; st.view = 0;
  for (int p = 0; p < PATTERNS; ++p) st.len[p] = 16;
  loadBeat(0, 0);                                            // A parte con un ritmo rock: si sente subito qualcosa
  loadBeat(1, 1);
  loadBeat(2, 2);                                            // D vuoto, per scrivere da zero
}
// Dati letti dalla flash (n byte). Se non tornano (prima accensione, versione diversa) si parte dai valori di fabbrica
static void restore(const uint8_t* data, size_t n) {
  defaults();
  if (!data || n != sizeof(Store)) return;
  Store s; memcpy(&s, data, sizeof s);
  if (s.ver != STORE_VER) return;
  if (s.bpm < BPM_MIN || s.bpm > BPM_MAX) s.bpm = 110;
  if (s.swing >= SWING_N) s.swing = 0;
  if (s.cur >= PATTERNS) s.cur = 0;
  s.link = s.link ? 1 : 0; s.view = s.view ? 1 : 0;
  for (int p = 0; p < PATTERNS; ++p) { if (s.len[p] < 1 || s.len[p] > STEPS) s.len[p] = 16; for (int t = 0; t < TRACKS; ++t) for (int k = 0; k < STEPS; ++k) if (s.cell[p][t][k] > 2) s.cell[p][t][k] = 0; }
  st = s;
}

// ---- tempo ----
// Il tempo e' UNO solo, quello del sequencer del synth (SPEED, parametro P_SEQ_TEMPO): girando i BPM qui o SPEED nel sequencer (o dal pannello web, o con
// un CC MIDI) cambiano tutti e due. Mentre il sequencer suona, i passi della batteria li da' lui (piu' lo swing): le due sequenze restano sulla stessa
// griglia di semicrome per sempre, senza derive. Da sola, la batteria ha il suo orologio, allo stesso tempo. Quando il sequencer parte, la batteria
// (se sta suonando) ricomincia da capo insieme a lui: il suo primo passo cade sul primo passo del sequencer. Se invece e' la batteria a partire con
// il sequencer gia' in moto, parte dal suo primo passo al prossimo passo del sequencer. LINK in piu' le fa partire e fermare insieme.
static inline float bpmNow() { return seq ? seq->bpm() : (float)st.bpm; }
static inline uint32_t periodUs() { return (uint32_t)(60000000.f / bpmNow() / 4.f + 0.5f); }
static inline uint32_t swingUs(int s) { return (s & 1) ? (uint32_t)((float)periodUs() * (2.f * (float)SWING_PCT[st.swing] / 100.f - 1.f)) : 0u; }   // i passi dispari arrivano in ritardo
// Imposta il tempo comune (lo scrive nel parametro del sequencer: pannello, preset e pagina web lo vedono da soli)
static void setTempo(float bpm) {
  if (bpm < 30.f) bpm = 30.f;
  if (bpm > 300.f) bpm = 300.f;
  if (eng) eng->setParam(pv::P_SEQ_TEMPO, log10f(bpm / 30.f));          // bpm = 30 x 10^n (pv_seq.h)
  st.bpm = (uint8_t)(bpm > 250.f ? 250.f : bpm);
}
static inline void begin(pvs::Sequencer* s, const bool* it, pv::Engine* e = nullptr) {
  seq = s; langIt = it; eng = e;
  if (st.ver != STORE_VER) defaults();
}

static void hit(int t, uint8_t vel, uint32_t nowMs) { pvdrum::trigger(TRACK_NOTE[t], vel); litAt[t] = nowMs ? nowMs : 1; }
static void fire(int s, uint32_t nowMs) {
  step = s; stepFiredUs = nowMs * 1000u;
  if (s == 0 && queued >= 0) { st.cur = (uint8_t)queued; queued = -1; changed(); }       // cambio di pattern a fine giro
  for (int t = 0; t < TRACKS; ++t) {
    const uint8_t v = st.cell[st.cur][t][s];
    if (skipOnce[t]) { skipOnce[t] = false; continue; }
    if (v && !muted(t)) hit(t, v == 2 ? VEL_ACC : VEL_ON, nowMs);
  }
}
static void start(uint32_t nowMs) {
  if (running) return;
  running = true; step = -1; gridUs = nowMs * 1000u; due = false; follow = false;
  for (int t = 0; t < TRACKS; ++t) skipOnce[t] = false;
  lastSeqStep = seq ? seq->step() : -1;                      // con il sequencer in moto si parte al suo prossimo passo
}
static void stop() { running = false; step = -1; due = false; follow = false; if (queued >= 0) { st.cur = (uint8_t)queued; queued = -1; } }
// PLAY / STOP: con LINK acceso comanda il sequencer del synth (la batteria lo segue)
static void toggle(uint32_t nowMs) {
  if (st.link && seq) { seq->toggle(nowMs); return; }
  if (running) stop(); else start(nowMs);
}

// Da chiamare ogni millisecondo (anche durante i ridisegni e con la pagina chiusa): non disegna
static void tick(uint32_t nowMs) {
  lastNowMs = nowMs;
  static bool prevSr = false;                                // il sequencer suonava gia' al giro prima
  const bool sr = seq && seq->running();
  if (st.link && seq) {                                      // LINK: parte e si ferma con il sequencer del synth
    if (sr && !running) {
      running = true; step = -1; due = false; follow = false; for (int t = 0; t < TRACKS; ++t) skipOnce[t] = false;
      lastSeqStep = prevSr ? seq->step() : -1;                 // partiti insieme: dal suo primo passo; LINK acceso a sequencer in moto: dal suo prossimo passo
    }
    if (!sr && running) { prevSr = sr; stop(); return; }
  }
  if (sr && !prevSr && running) {                            // il sequencer e' appena partito: la batteria ricomincia da capo con lui
    step = -1; lastSeqStep = -1; due = false; follow = false;
    for (int t = 0; t < TRACKS; ++t) skipOnce[t] = false;
  }
  prevSr = sr;
  if (!running) return;
  const uint32_t nowUs = nowMs * 1000u, per = periodUs();
  if (seq && seq->running() && seq->step() >= 0) {           // il sequencer del synth suona: un passo di batteria per ogni suo passo
    follow = true;
    const int ss = seq->step();
    if (ss != lastSeqStep) {
      if (due) fire((step + 1) % len(), nowMs);              // (passo in swing non ancora suonato: ritardo enorme del ciclo, lo si suona ora)
      lastSeqStep = ss; gridUs = nowUs; due = true;
    }
    if (due) {
      const int next = (step + 1) % len();
      if ((int32_t)(nowUs - (gridUs + swingUs(next))) >= 0) { fire(next, nowMs); due = false; }
    }
    return;
  }
  if (follow) {                                              // il sequencer si e' appena fermato: la batteria continua da sola, sulla stessa griglia
    follow = false;
    if (!due) gridUs += per;                                 // il passo dell'ultimo colpo del sequencer e' gia' suonato: il prossimo e' un periodo dopo
    due = false;
    lastSeqStep = -1;
  }
  if (sr) return;                                            // sequencer partito ma senza ancora il primo passo: la batteria lo aspetta
  if ((int32_t)(nowUs - gridUs) > (int32_t)(4 * per)) gridUs = nowUs;      // molto in ritardo (ridisegno lungo): si riparte senza rincorrere
  const int next = (step + 1) % len();
  if ((int32_t)(nowUs - (gridUs + swingUs(next))) < 0) return;
  fire(next, nowMs);
  gridUs += per;
}

// ---- comandi ----
static void selectPattern(int p, uint32_t nowMs) {
  if (p == st.cur && queued < 0) return;
  if (running) queued = p == st.cur ? -1 : p;               // in moto: si cambia a fine giro
  else { st.cur = (uint8_t)p; queued = -1; changed(); }
  (void)nowMs;
}
static void pressBtn(int b, uint32_t nowMs) {
  if (b != BT_CLEAR) clearArmed = false;
  switch (b) {
    case BT_PLAY: toggle(nowMs); break;
    case BT_REC: recOn = !recOn; break;
    case BT_VIEW: st.view = st.view ? 0 : 1; changed(); break;
    case BT_PA: case BT_PB: case BT_PC: case BT_PD: selectPattern(b - BT_PA, nowMs); break;
    case BT_BEAT: {
      const int bi = beatNext; beatNext = (beatNext + 1) % BEATS_N;
      loadBeat(st.cur, bi);
      const bool synthSeq = seq && seq->running();
      if (!synthSeq) setTempo((float)BEATS[bi].bpm);         // il tempo del ritmo, ma non se il sequencer del synth sta suonando (non gli si cambia il tempo sotto i piedi)
      char m[40]; snprintf(m, sizeof m, synthSeq ? "BEAT: %s" : "BEAT: %s  %d BPM", BEATS[bi].name, (int)BEATS[bi].bpm); setMessage(m, nowMs);
      changed();
      break;
    }
    case BT_SWING: st.swing = (uint8_t)((st.swing + 1) % SWING_N); changed(); break;
    case BT_LEN: { int i = 0; for (int k = 0; k < LEN_N; ++k) if (LEN_OPT[k] == len()) i = k; st.len[st.cur] = LEN_OPT[(i + 1) % LEN_N]; if (step >= len()) step = len() - 1; changed(); break; }
    case BT_LINK:
      if (running && !st.link && !(seq && seq->running())) stop();   // da sola e con LINK: parte e si ferma con il sequencer, che e' fermo
      st.link = st.link ? 0 : 1; changed();
      setMessage(st.link ? T("LINK: STARTS AND STOPS WITH THE SEQUENCER", "LINK: PARTE E SI FERMA COL SEQUENCER") : T("LINK OFF: OWN PLAY/STOP, SAME TEMPO", "LINK SPENTO: PLAY/STOP PROPRI, STESSO TEMPO"), nowMs);
      break;
    case BT_CLEAR:
      if (clearArmed && nowMs - clearArmedAt < 3000) {
        clearArmed = false;
        memset(st.cell[st.cur], 0, sizeof st.cell[st.cur]);
        setMessage(T("PATTERN CLEARED", "PATTERN CANCELLATO"), nowMs); changed();
      } else { clearArmed = true; clearArmedAt = nowMs; }
      break;
    case BT_EXIT: exitReq = true; break;
    default: break;
  }
}
// BPM a passi interi (il tempo comune): lo usa l'encoder se lo sketch non lo collega alla manopola SPEED del sequencer
static void bpmStep(int detents) {
  int v = (int)(bpmNow() + 0.5f) + detents * (abs(detents) > 2 ? 2 : 1);
  if (v < BPM_MIN) v = BPM_MIN;
  if (v > BPM_MAX) v = BPM_MAX;
  setTempo((float)v);
}
// Pulsante dell'encoder: breve = play/stop, lungo = torna al pannello
static void button(bool longPress, uint32_t nowMs) { if (longPress) exitReq = true; else toggle(nowMs); }

// Colpo suonato a mano: si sente subito; con REC acceso e la batteria in moto si scrive nel passo piu' vicino
static void padHit(int t, uint8_t vel, uint32_t nowMs) {
  hit(t, vel, nowMs);
  if (!recOn || !running || step < 0) return;
  const uint32_t el = nowMs * 1000u - stepFiredUs;
  int target = step;
  if (el > periodUs() / 2) { target = (step + 1) % len(); skipOnce[t] = true; }   // piu' vicino al passo dopo: lo si scrive li', e quel passo non lo ripete
  st.cell[st.cur][t][target] = vel >= 118 ? 2 : 1;
  changed();
}

// ---- dove cade il dito ----
static inline int btnAt(int x, int y) {
  if (y < BTN_Y || y >= BTN_Y + BTN_H || x < BTN_X0) return -1;
  const int b = (x - BTN_X0) / BTN_P;
  return b < BT_N && (x - BTN_X0) % BTN_P < BTN_W ? b : -1;
}
static inline bool cellAt(int x, int y, int* t, int* s) {
  if (st.view || y < GRID_Y || y >= GRID_Y + GRID_H || x < GX0 || x >= GX0 + STEPS * CW) return false;
  *t = (y - GRID_Y) / ROW_H; *s = (x - GX0) / CW;
  return true;
}
static inline int nameAt(int x, int y) {
  if (st.view || x >= NAME_W || y < GRID_Y || y >= GRID_Y + GRID_H) return -1;
  return (y - GRID_Y) / ROW_H;
}
static inline void padRect(int t, int* x, int* y) { *x = PAD_X0 + (t % 4) * (PAD_W + PAD_GAP); *y = PAD_Y + (t / 4) * (PAD_H + PAD_GAP); }
static inline int padAt(int x, int y, int* relY) {
  if (!st.view) return -1;
  for (int t = 0; t < TRACKS; ++t) { int px, py; padRect(t, &px, &py); if (x >= px && x < px + PAD_W && y >= py && y < py + PAD_H) { *relY = y - py; return t; } }
  return -1;
}

// Le dita sullo schermo (fino a 5, coordinate logiche): da chiamare a ogni lettura del touch
static void touch(int n, const int* xs, const int* ys, uint32_t nowMs) {
  if (!active) return;
  if (n > 0) noTouchSince = nowMs;
  if (waitLift) { if (n == 0 && nowMs - noTouchSince > LIFT_MS) waitLift = false; return; }
  bool anyCell = false;
  for (int t = 0; t < TRACKS; ++t) for (int s = 0; s < STEPS; ++s) if (cellDown[t][s]) anyCell = true;
  for (int i = 0; i < n; ++i) {
    const int x = xs[i], y = ys[i];
    if (y < HEAD_H) continue;                                // l'intestazione e' per lo swipe
    const int b = btnAt(x, y);
    if (b >= 0) { btnSeen[b] = nowMs; if (!btnDown[b]) { btnDown[b] = true; pressBtn(b, nowMs); } continue; }
    const int nm = nameAt(x, y);
    if (nm >= 0) { nameSeen[nm] = nowMs; if (!nameDown[nm]) { nameDown[nm] = true; st.mute ^= (uint8_t)(1u << nm); changed(); } continue; }
    int ry = 0;
    if (padAt(x, y, &ry) >= 0) continue;                     // i pad li gestisce pads(), con i rapporti nuovi del touch
    int t, s;
    if (cellAt(x, y, &t, &s)) {
      cellSeen[t][s] = nowMs;
      if (!cellDown[t][s]) {
        cellDown[t][s] = true;
        uint8_t& c = st.cell[st.cur][t][s];
        if (!anyCell || paintVal < 0) paintVal = (c + 1) % 3;    // il primo passo toccato decide il valore, gli altri lo copiano
        if (c != paintVal) { c = (uint8_t)paintVal; changed(); }
        if (c && !running && !muted(t)) hit(t, c == 2 ? VEL_ACC : VEL_ON, nowMs);   // da fermo si sente cosa si e' scritto
        anyCell = true;
      }
    }
  }
  for (int b = 0; b < BT_N; ++b) if (btnDown[b] && nowMs - btnSeen[b] > REARM_MS) btnDown[b] = false;
  for (int t = 0; t < TRACKS; ++t) {
    if (nameDown[t] && nowMs - nameSeen[t] > REARM_MS) nameDown[t] = false;
    for (int s = 0; s < STEPS; ++s) if (cellDown[t][s] && nowMs - cellSeen[t][s] > REARM_MS) cellDown[t][s] = false;
  }
  bool still = false;
  for (int t = 0; t < TRACKS && !still; ++t) for (int s = 0; s < STEPS; ++s) if (cellDown[t][s]) { still = true; break; }
  if (!still) paintVal = -1;
}

// I pad (vista PADS): da chiamare a ogni lettura del touch. fresh = il controller ha mandato un rapporto nuovo, e allora n e' il numero vero di dita
// (0 = tutte alzate). Senza rapporto nuovo non e' cambiato niente (il GT911 aggiorna ogni 10 ms circa: molte letture non portano dati).
// Un pad suona quando le dita sopra di lui aumentano: cosi' si puo' ribatterlo veloce quanto si vuole, senza aspettare tempi di sicurezza.
static void pads(bool fresh, int n, const int* xs, const int* ys, uint32_t nowMs) {
  uint8_t cnt[TRACKS]; int maxRy[TRACKS];
  for (int t = 0; t < TRACKS; ++t) { cnt[t] = 0; maxRy[t] = 0; }
  if (!active || !st.view || waitLift) { for (int t = 0; t < TRACKS; ++t) padCnt[t] = 0; lastFreshMs = nowMs; return; }
  if (fresh) {
    lastFreshMs = nowMs;
    for (int i = 0; i < n && i < 5; ++i) {
      if (ys[i] < HEAD_H) continue;
      int ry = 0; const int t = padAt(xs[i], ys[i], &ry);
      if (t < 0) continue;
      if (cnt[t] < 5) ++cnt[t];
      if (ry > maxRy[t]) maxRy[t] = ry;
    }
  } else if (nowMs - lastFreshMs <= STALE_MS) return;        // nessun dato nuovo: le dita sono dove erano
  for (int t = 0; t < TRACKS; ++t) {
    if (cnt[t] > padCnt[t]) { const int v = 70 + 57 * maxRy[t] / PAD_H; padHit(t, (uint8_t)(v > 127 ? 127 : v), nowMs); }   // piu' in basso = piu' forte
    padCnt[t] = cnt[t];
  }
}

// ---- disegno ----
static int cellSig[TRACKS][STEPS], nameSig[TRACKS], padSig[TRACKS], ledSig[STEPS], btnSig[BT_N];
static char infoShown[120];
static int viewShown = -1;
static inline bool lit(int t) { return litAt[t] && lastNowMs - litAt[t] < 110; }

static void drawHead() {
  fillRect(0, 0, LW, HEAD_H, D_BG);
  text(8, 6, "DRUM STATION", pv_font_big, D_AMBER);
  fillRect(0, HEAD_H - 2, LW, 1, D_LINE);
}
static void drawInfo() {
  char b[120];
  const bool msg = messageAt && lastNowMs - messageAt < 2500;
  if (msg) snprintf(b, sizeof b, "%s", message);
  else {
    char q[16] = ""; if (queued >= 0) snprintf(q, sizeof q, " > %c", 'A' + queued);
    snprintf(b, sizeof b, "PATTERN %c%s   %d BPM%s   SWING %d%%   %d STEPS%s", 'A' + st.cur, q, (int)(bpmNow() + 0.5f), st.link ? " (LINK)" : (follow ? " (SEQ)" : ""), SWING_PCT[st.swing], len(), recOn ? "   REC" : "");
  }
  if (!strcmp(b, infoShown)) return;
  strcpy(infoShown, b);
  fillRect(150, 0, LW - 150, HEAD_H - 3, D_BG);
  text(160, 6, b, pv_font_small, msg ? D_AMBER : (recOn ? rgb(0xFF, 0x70, 0x60) : D_TEXT));
  text(160, 26, T("SWIPE DOWN HERE: BACK TO THE PANEL", "SWIPE IN GIU' QUI: TORNA AL PANNELLO"), pv_font_small, D_DIM);
}
static inline int cellSignature(int t, int s) {
  return st.cell[st.cur][t][s] | (step == s && running ? 4 : 0) | (muted(t) ? 8 : 0) | (s < len() ? 16 : 0) | (st.cur << 5);
}
static void drawCell(int t, int s) {
  const int x = GX0 + s * CW, y = GRID_Y + t * ROW_H, v = st.cell[st.cur][t][s];
  const bool play = step == s && running, inLen = s < len(), m = muted(t);
  fillRect(x, y, CW, ROW_H, play ? D_PLAYBG : D_BG);
  uint16_t c;
  if (!inLen) c = D_OUT;
  else if (v) c = m ? D_DIM : TRACK_COL[t];
  else c = ((s / 4) & 1) ? D_CELL : D_CELL2;                // i quarti si distinguono a colpo d'occhio
  fillRect(x + 3, y + 3, CW - 6, ROW_H - 6, c);
  if (v == 2 && inLen) { fillRect(x + 3, y + 3, CW - 6, 7, D_WHITE); }   // accento: la striscia bianca in alto
  if (play) roundRect(x + 1, y + 1, CW - 2, ROW_H - 2, 3, 1.6f, D_GREEN);
}
static void drawName(int t) {
  const int y = GRID_Y + t * ROW_H; const bool m = muted(t), l = lit(t);
  fillRect(0, y, NAME_W, ROW_H, D_BG);
  fillRect(4, y + 4, 6, ROW_H - 8, m ? D_DIM : TRACK_COL[t]);
  if (l && !m) fillRect(12, y + 4, NAME_W - 14, ROW_H - 8, rgb(0x30, 0x30, 0x30));
  text(16, y + (ROW_H - pv_font_small.h) / 2 - (m ? 6 : 0), TRACK_NAME[t], pv_font_small, m ? D_DIM : D_TEXT);
  if (m) text(16, y + ROW_H / 2 + 2, "MUTE", pv_font_small, D_RED);
}
static void drawPad(int t) {
  int x, y; padRect(t, &x, &y);
  const bool m = muted(t), l = lit(t);
  const uint16_t c = TRACK_COL[t];
  fillRect(x, y, PAD_W, PAD_H, D_BG);
  roundRect(x + 2, y + 2, PAD_W - 4, PAD_H - 4, 10, 0, l ? c : rgb(0x1C, 0x1C, 0x20));
  roundRect(x + 2, y + 2, PAD_W - 4, PAD_H - 4, 10, 2.2f, m ? D_DIM : c);
  text(x + PAD_W / 2, y + PAD_H / 2 - 12, TRACK_NAME[t], pv_font_big, l ? D_BG : (m ? D_DIM : c), AL_CENTER);
  if (m) text(x + PAD_W / 2, y + PAD_H / 2 + 14, "MUTE", pv_font_small, D_RED, AL_CENTER);
}
static void drawLed(int s) {                                 // fila dei passi sopra i pad
  const int w = (LW - 8) / STEPS, x = 4 + s * w;
  const bool play = step == s && running, inLen = s < len();
  fillRect(x, LED_Y, w, LED_H, D_BG);
  fillRect(x + 2, LED_Y + 2, w - 4, LED_H - 4, play ? D_GREEN : (!inLen ? D_OUT : ((s % 4) == 0 ? D_LINE : D_CELL2)));
}
static inline int btnSignature(int b) {
  switch (b) {
    case BT_PLAY: return running ? 1 : 0;
    case BT_REC: return recOn;
    case BT_VIEW: return st.view;
    case BT_PA: case BT_PB: case BT_PC: case BT_PD: { const int p = b - BT_PA; return (st.cur == p ? 1 : 0) | (queued == p ? 2 + ((lastNowMs / 250) & 1) * 4 : 0); }
    case BT_SWING: return st.swing;
    case BT_LEN: return len();
    case BT_LINK: return st.link;
    case BT_CLEAR: return clearArmed && lastNowMs - clearArmedAt < 3000;
    default: return 0;
  }
}
static void drawBtn(int b) {
  const int x = BTN_X0 + b * BTN_P;
  uint16_t fill = rgb(0x2A, 0x2A, 0x2A), edge = rgb(0x8C, 0x8C, 0x8C), fg = rgb(0xF2, 0xF2, 0xF2);
  char lab[12]; const char* s = lab;
  switch (b) {
    case BT_PLAY: if (running) { s = "STOP"; fill = D_GREEN2; edge = D_GREEN; } else { s = "PLAY"; fg = D_GREEN; } break;
    case BT_REC: s = "REC"; if (recOn) { fill = D_RED; edge = D_WHITE; } else fg = rgb(0xFF, 0x60, 0x50); break;
    case BT_VIEW: s = st.view ? "STEPS" : "PADS"; edge = D_AMBER; fg = D_AMBER; break;
    case BT_PA: case BT_PB: case BT_PC: case BT_PD: {
      const int p = b - BT_PA;
      snprintf(lab, sizeof lab, "%c", 'A' + p);
      if (st.cur == p) { fill = D_AMBER; fg = D_BG; edge = D_WHITE; }
      else if (queued == p) { edge = D_AMBER; fg = D_AMBER; if ((lastNowMs / 250) & 1) fill = rgb(0x50, 0x38, 0x08); }
      break;
    }
    case BT_BEAT: s = "BEAT"; fill = rgb(0x4A, 0x20, 0x90); edge = rgb(0xC0, 0x90, 0xFF); break;
    case BT_SWING: s = "SWING"; if (st.swing) { edge = rgb(0x30, 0x90, 0xE8); fg = rgb(0x60, 0xB0, 0xFF); } break;
    case BT_LEN: snprintf(lab, sizeof lab, "LEN %d", len()); break;
    case BT_LINK: s = "LINK"; if (st.link) { fill = rgb(0x10, 0x40, 0x60); edge = rgb(0x30, 0x90, 0xE8); fg = rgb(0x90, 0xD0, 0xFF); } else fg = D_DIM; break;
    case BT_CLEAR: if (clearArmed && lastNowMs - clearArmedAt < 3000) { s = "SURE?"; fill = D_RED; edge = D_WHITE; } else s = "CLEAR"; break;
    default: s = "EXIT"; edge = D_AMBER; fg = D_AMBER; break;
  }
  fillRect(x, BTN_Y, BTN_W, BTN_H, D_BG);
  roundRect(x, BTN_Y, BTN_W, BTN_H, 6, 0, fill);
  roundRect(x, BTN_Y, BTN_W, BTN_H, 6, 1.2f, edge);
  const PvFont& f = (b >= BT_PA && b <= BT_PD) ? pv_font_big : pv_font_small;
  text(x + BTN_W / 2, BTN_Y + (BTN_H - f.h) / 2, s, f, fg, AL_CENTER);
}
static void clearSigs() {
  for (int t = 0; t < TRACKS; ++t) { nameSig[t] = -1; padSig[t] = -1; for (int s = 0; s < STEPS; ++s) cellSig[t][s] = -1; }
  for (int s = 0; s < STEPS; ++s) ledSig[s] = -1;
  for (int b = 0; b < BT_N; ++b) btnSig[b] = -1;
  infoShown[0] = 0;
}
// Disegna quello che e' cambiato: da chiamare circa ogni 30 ms
static void frame() {
  if (!active) return;
  if (clearArmed && lastNowMs - clearArmedAt >= 3000) clearArmed = false;
  if (viewShown != st.view) {                                // cambio di vista: si pulisce la zona centrale
    viewShown = st.view;
    fillRect(0, HEAD_H, LW, BTN_Y - HEAD_H, D_BG);
    clearSigs();
  }
  drawInfo();
  if (!st.view) {
    for (int t = 0; t < TRACKS; ++t) {
      const int ns = (muted(t) ? 1 : 0) | (lit(t) ? 2 : 0);
      if (ns != nameSig[t]) { nameSig[t] = ns; drawName(t); }
      for (int s = 0; s < STEPS; ++s) { const int cs = cellSignature(t, s); if (cs != cellSig[t][s]) { cellSig[t][s] = cs; drawCell(t, s); } }
    }
  } else {
    for (int s = 0; s < STEPS; ++s) { const int ls = (step == s && running ? 1 : 0) | (s < len() ? 2 : 0); if (ls != ledSig[s]) { ledSig[s] = ls; drawLed(s); } }
    for (int t = 0; t < TRACKS; ++t) { const int ps = (muted(t) ? 1 : 0) | (lit(t) ? 2 : 0); if (ps != padSig[t]) { padSig[t] = ps; drawPad(t); } }
  }
  for (int b = 0; b < BT_N; ++b) { const int s = btnSignature(b); if (s != btnSig[b]) { btnSig[b] = s; drawBtn(b); } }
}
static void drawPage() {
  fillRect(0, 0, LW, LH, D_BG);
  drawHead();
  viewShown = -1;
  frame();
}
static inline void enter() { active = true; exitReq = false; waitLift = true; }
static void leave() {
  active = false; recOn = false; clearArmed = false; paintVal = -1;
  for (int b = 0; b < BT_N; ++b) btnDown[b] = false;
  for (int t = 0; t < TRACKS; ++t) { nameDown[t] = false; padCnt[t] = 0; for (int s = 0; s < STEPS; ++s) cellDown[t][s] = false; }
}
static inline bool inHead(int y) { return y < HEAD_H; }

}  // namespace pvdst

// pv_keys.h - Pagina KEYS (swipe a destra dal pannello): grande tastiera a sfioramento e doppio pentagramma per comporre la sequenza.
//
// Tastiera: 16 tasti bianchi con i neri, accordi con piu' dita (il GT911 ne legge 5), glissando facendo scivolare il dito, dinamica (piu' in basso sul tasto = piu' forte).
// Pentagramma: i 16 passi del sequencer con il cursore di scrittura e la posizione che suona; a destra le note tenute in questo momento e il nome dell'accordo.
// Comandi: REC (ogni nota suonata, anche da tastiera MIDI, va nel passo del cursore e il cursore avanza), <- (cancella l'ultimo passo), REST (pausa), CLEAR, UNDO (annulla l'ultima
// modifica; premuto di nuovo la ripristina), MAGIC (compone una melodia nella scala scelta e la fa partire), PLAY, SCALE e ROOT (evidenziano la scala sui tasti), OCT- e OCT+, EXIT.
// La sequenza sono i parametri P_SEQ_* del motore: fa parte del preset, si salva con SAVE e si vede anche nella pagina sequencer.
// Indipendente dall'hardware: si prova su PC.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "pv_gfx.h"
#include "pv_dsp.h"
#include "pv_seq.h"

namespace pvkeys {
using namespace pvg;

// ---- teoria musicale (logica pura) ----
static const char* const PC_NAME[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const uint8_t PC_DIA[12] = {0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6};       // posizione sul rigo dentro l'ottava
static inline bool pcIsSharp(int pc) { return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; }
enum { SC_OFF = 0, SC_MAJOR, SC_MINOR, SC_PENTA, SC_BLUES, SC_DORIAN, SC_N };
static const char* const SCALE_NAME[SC_N] = {"OFF", "MAJOR", "MINOR", "PENTATONIC", "BLUES", "DORIAN"};
static const uint16_t SCALE_BITS[SC_N] = {0x000, 0xAB5, 0x5AD, 0x4A9, 0x4E9, 0x6AD};   // bit n = n semitoni sopra la tonica
static inline bool inScale(int note, int kind, int root) { return kind != SC_OFF && ((SCALE_BITS[kind] >> (((note - root) % 12 + 12) % 12)) & 1); }

// Nome dell'accordo dalle note tenute: prima prova come tonica il basso, poi le altre note (rivolti)
static void chordName(const uint8_t* notes, int n, char* out, size_t sz) {
  out[0] = 0;
  if (n <= 0) return;
  if (n == 1) { snprintf(out, sz, "%s%d", PC_NAME[notes[0] % 12], notes[0] / 12 - 1); return; }
  int lo = notes[0]; uint32_t set = 0;
  for (int i = 0; i < n; ++i) { if (notes[i] < lo) lo = notes[i]; set |= 1u << (notes[i] % 12); }
  static const struct { uint16_t bits; const char* suf; } T[] = {
    {0x091, ""}, {0x089, "m"}, {0x891, "maj7"}, {0x491, "7"}, {0x489, "m7"}, {0x049, "dim"}, {0x249, "dim7"}, {0x449, "m7b5"}, {0x111, "aug"},
    {0x0A1, "sus4"}, {0x085, "sus2"}, {0x291, "6"}, {0x289, "m6"}, {0x095, "add9"}, {0x081, "5"},
  };
  for (int r = 0; r < 12; ++r) {
    const int root = (lo + r) % 12;
    if (!((set >> root) & 1)) continue;
    const uint32_t rel = ((set >> root) | (set << (12 - root))) & 0xFFFu;
    for (const auto& t : T) if (t.bits == rel) { snprintf(out, sz, "%s%s", PC_NAME[root], t.suf); return; }
  }
  snprintf(out, sz, "%d NOTES", n);
}

// Melodia: un motivo di 4 passi sui gradi della scala, ripetuto e variato (A A' B A''), che finisce sulla tonica. out[i] = nota MIDI, -1 = pausa
struct Rng { uint32_t s; uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; } int upTo(int n) { return (int)(next() % (uint32_t)n); } };
static void composeMelody(uint32_t seed, int kind, int root, int lowNote, int highNote, int len, int* out) {
  Rng r{seed * 2654435761u + 0x9E3779B9u}; if (!r.s) r.s = 1;
  for (int i = 0; i < 6; ++i) r.next();
  if (kind == SC_OFF) { kind = SC_PENTA; root = 9; }         // senza scala: pentatonica di La, che suona sempre bene
  int sc[64]; int ns = 0;
  for (int n = lowNote; n <= highNote && ns < 64; ++n) if (inScale(n, kind, root)) sc[ns++] = n;
  if (ns < 2) { for (int i = 0; i < len; ++i) out[i] = -1; return; }
  const int mid = (lowNote + highNote) / 2;
  int home = -1;                                             // la tonica piu' vicina al centro: e' il punto di partenza e di arrivo
  for (int i = 0; i < ns; ++i) if (((sc[i] - root) % 12 + 12) % 12 == 0 && (home < 0 || abs(sc[i] - mid) < abs(sc[home] - mid))) home = i;
  if (home < 0) home = ns / 2;
  static const int8_t STEPS[8] = {1, -1, 2, -2, 1, -1, 3, -3};
  int motif[4]; for (int i = 0; i < 4; ++i) motif[i] = STEPS[r.upTo(8)];
  int deg = home;
  for (int i = 0; i < len; ++i) {
    const int section = (i / 4) & 3, p = i % 4;
    if (p == 0 && section == 0) deg = home;
    else if (p == 0 && section == 2) deg = home + 2 + r.upTo(3);   // terza frase (B): riparte piu' in alto
    int d = motif[p];
    if (section == 1 && p == 3) d = -d;                      // A': l'ultimo passo cambia direzione
    if (section == 3 && p >= 2) d = home > deg ? 1 : (home < deg ? -1 : 0);   // A'': si torna verso casa
    if (i > 0) deg += d;
    if (deg < 0) deg = 1;
    if (deg > ns - 1) deg = ns - 2;
    const bool rest = i > 0 && (i & 3) != 0 && r.upTo(7) == 0;
    out[i] = rest ? -1 : sc[deg];
  }
  out[len - 1] = sc[home];
}

// ---- geometria ----
static const int STAFF_H = 186;                              // la parte alta: pentagramma e riga di stato
static const int BTN_Y = 190, BTN_H = 40, BTN_X0 = 4, BTN_P = 66, BTN_W = 64;
static const int KEY_Y = 234, KEY_H = LH - KEY_Y, N_WHITE = 16, WHITE_W = LW / N_WHITE, BLACK_W = 32, BLACK_H = 150;
static const int COL_X0 = 74, COL_W = 38, N_COLS = 16, LIVE_X = 690, LIVE_W = 106, CLEF_W = 72;
static const int NOTES_H = 164;                              // altezza delle colonne (righi e numeri del passo)
enum { BT_REC = 0, BT_BACK, BT_REST, BT_CLEAR, BT_UNDO, BT_MAGIC, BT_PLAY, BT_SCALE, BT_ROOT, BT_OCTDN, BT_OCTUP, BT_EXIT, BT_N };
static const int WHITE_OFS[7] = {0, 2, 4, 5, 7, 9, 11};
static const int BASE_MIN = 36, BASE_MAX = 60;               // la tastiera copre 26 semitoni sopra la base: resta dentro il sequencer (36..95)

// y della nota sul rigo: il Do centrale (60) sta a meta' tra i due pentagrammi; ogni grado sono 4 pixel
static const int Y_C4 = 84;
static inline int staffY(int note) { const int oct = note / 12 - 5, dia = oct * 7 + PC_DIA[note % 12]; return Y_C4 - dia * 4; }

// ---- colori ----
static constexpr uint16_t K_BG = rgb(0, 0, 0), K_LINE = rgb(0x70, 0x70, 0x70), K_LINE_DIM = rgb(0x30, 0x30, 0x30), K_NOTE = rgb(0xF4, 0xF4, 0xF4), K_NOTE_DIM = rgb(0x5C, 0x5C, 0x5C);
static constexpr uint16_t K_AMBER = rgb(0xFF, 0xB0, 0x20), K_PLAY = rgb(0x30, 0xE6, 0x90), K_PLAY_BG = rgb(0x0C, 0x30, 0x20), K_CURSOR_BG = rgb(0x38, 0x26, 0x06), K_TEXT = rgb(0xC8, 0xC8, 0xC8);
static constexpr uint16_t K_WHITE = rgb(0xEE, 0xEC, 0xE4), K_WHITE2 = rgb(0xC4, 0xC2, 0xBA), K_BLACK = rgb(0x16, 0x16, 0x18), K_BLACK2 = rgb(0x46, 0x46, 0x4A);
static constexpr uint16_t K_HELD = rgb(0xFF, 0xA8, 0x18), K_HELD2 = rgb(0xC8, 0x78, 0x08), K_SEQ = rgb(0x30, 0xD8, 0x88), K_SEQ2 = rgb(0x14, 0x90, 0x58), K_SCALE = rgb(0x30, 0x90, 0xE8), K_ROOT = rgb(0xE8, 0x38, 0x28);

// ---- stato ----
static pv::Engine* eng = nullptr;
static pvs::Sequencer* seq = nullptr;
static bool active = false, recOn = false, exitReq = false;
static int cursor = 0, base = 48, scaleKind = SC_OFF, scaleRoot = 0;
static bool touchHeld[128], midiHeld[128];
static uint32_t touchSeen[128];
static const uint32_t KEY_GRACE_MS = 60;                     // il touch puo' perdere il contatto per un istante: una nota si spegne solo dopo questa assenza
static const uint32_t BTN_REARM_MS = 120;
static uint32_t btnSeen[BT_N];
static bool btnDown[BT_N];
struct Undo { float v[33]; int cursor; bool valid; };
static Undo undoBuf;
static uint32_t magicCount = 0;

static inline void begin(pv::Engine* e, pvs::Sequencer* s) { eng = e; seq = s; }
static inline int keyNote(int w) { return base + 12 * (w / 7) + WHITE_OFS[w % 7]; }
static inline bool hasBlackAfter(int w) { const int o = w % 7; return w < N_WHITE - 1 && o != 2 && o != 6; }   // nero tra il tasto w e il successivo
// Il tasto sotto il dito: nota MIDI, o -1
static inline int keyAt(int x, int y) {
  if (y < KEY_Y || x < 0 || x >= LW) return -1;
  const int w = x / WHITE_W;
  if (y < KEY_Y + BLACK_H) {
    const int inside = x % WHITE_W;
    if (inside >= WHITE_W - BLACK_W / 2 && hasBlackAfter(w)) return keyNote(w) + 1;
    if (inside < BLACK_W / 2 && w > 0 && hasBlackAfter(w - 1)) return keyNote(w - 1) + 1;
  }
  return keyNote(w);
}
static inline int btnAt(int x, int y) {
  if (y < BTN_Y || y >= BTN_Y + BTN_H || x < BTN_X0) return -1;
  const int b = (x - BTN_X0) / BTN_P;
  return b < BT_N ? b : -1;
}

// ---- scrittura della sequenza ----
static inline void setStep(int s, int note) {                // note < 0 = pausa
  if (note < 0) { eng->setParam((pv::ParamId)(pv::P_SEQ_OCT0 + s), 0.f); return; }
  const int rel = note - pvs::BASE_NOTE;
  eng->setParam((pv::ParamId)(pv::P_SEQ_OCT0 + s), (float)(rel / 12 + 1) / (float)(pvs::OCTAVES - 1));
  eng->setParam((pv::ParamId)(pv::P_SEQ_NOTE0 + s), (float)(rel % 12) / (float)(pvs::NOTES - 1));
}
static inline void setLen(int len) { eng->setParam(pv::P_SEQ_LEN, (float)(len - 1) / 15.f); }
static void snapshot() {
  for (int s = 0; s < 16; ++s) { undoBuf.v[s] = eng->getParam((pv::ParamId)(pv::P_SEQ_OCT0 + s)); undoBuf.v[16 + s] = eng->getParam((pv::ParamId)(pv::P_SEQ_NOTE0 + s)); }
  undoBuf.v[32] = eng->getParam(pv::P_SEQ_LEN);
  undoBuf.cursor = cursor; undoBuf.valid = true;
}
static void undoSwap() {                                     // annulla; premuto di nuovo ripristina
  if (!undoBuf.valid) return;
  const Undo old = undoBuf;
  snapshot();
  for (int s = 0; s < 16; ++s) { eng->setParam((pv::ParamId)(pv::P_SEQ_OCT0 + s), old.v[s]); eng->setParam((pv::ParamId)(pv::P_SEQ_NOTE0 + s), old.v[16 + s]); }
  eng->setParam(pv::P_SEQ_LEN, old.v[32]);
  cursor = old.cursor;
}
static void record(int note) {
  if (note < pvs::BASE_NOTE || note > 95) return;
  snapshot();
  setStep(cursor, note);
  if (cursor + 1 > seq->length()) setLen(cursor + 1);
  cursor = (cursor + 1) % N_COLS;
}

// ---- comandi ----
static void pressBtn(int b, uint32_t nowMs) {
  switch (b) {
    case BT_REC: recOn = !recOn; break;
    case BT_BACK: {
      const int prev = (cursor + N_COLS - 1) % N_COLS;
      snapshot(); setStep(prev, -1); cursor = prev;
      if (prev + 1 == seq->length() && prev > 0) setLen(prev);
      break;
    }
    case BT_REST:
      snapshot(); setStep(cursor, -1);
      if (cursor + 1 > seq->length()) setLen(cursor + 1);
      cursor = (cursor + 1) % N_COLS;
      break;
    case BT_CLEAR:
      snapshot(); for (int s = 0; s < N_COLS; ++s) setStep(s, -1);
      setLen(1); cursor = 0;
      break;
    case BT_UNDO: undoSwap(); break;
    case BT_MAGIC: {
      snapshot();
      int len = seq->length(); if (len < 8) len = 16;
      int m[16];
      composeMelody(nowMs + ++magicCount * 7919u, scaleKind, scaleRoot, base, base + 26 > 95 ? 95 : base + 26, len, m);
      for (int s = 0; s < len; ++s) setStep(s, m[s]);
      setLen(len); cursor = 0;
      if (!seq->running()) seq->start(nowMs);
      break;
    }
    case BT_PLAY: seq->toggle(nowMs); break;
    case BT_SCALE: scaleKind = (scaleKind + 1) % SC_N; break;
    case BT_ROOT: scaleRoot = (scaleRoot + 1) % 12; break;
    case BT_OCTDN: if (base - 12 >= BASE_MIN) base -= 12; break;
    case BT_OCTUP: if (base + 12 <= BASE_MAX) base += 12; break;
    case BT_EXIT: exitReq = true; break;
    default: break;
  }
}

// Le dita sullo schermo (fino a 5, coordinate logiche): da chiamare a ogni lettura del touch. Le note seguono le dita: scivolando si passa da un tasto all'altro
static void touch(int n, const int* xs, const int* ys, uint32_t nowMs) {
  if (!active) return;
  for (int i = 0; i < n; ++i) {
    const int b = btnAt(xs[i], ys[i]);
    if (b >= 0) { btnSeen[b] = nowMs; if (!btnDown[b]) { btnDown[b] = true; pressBtn(b, nowMs); } continue; }
    const int note = keyAt(xs[i], ys[i]);
    if (note < 0) continue;
    touchSeen[note] = nowMs;
    if (!touchHeld[note]) {
      touchHeld[note] = true;
      const int vel = 60 + 67 * (ys[i] - KEY_Y) / KEY_H;     // piu' in basso sul tasto = piu' forte
      eng->noteOn((uint8_t)note, (uint8_t)(vel > 127 ? 127 : vel));
      if (recOn) record(note);
    }
  }
  for (int k = 0; k < 128; ++k) if (touchHeld[k] && nowMs - touchSeen[k] > KEY_GRACE_MS) { touchHeld[k] = false; eng->noteOff((uint8_t)k); }
  for (int b = 0; b < BT_N; ++b) if (btnDown[b] && nowMs - btnSeen[b] > BTN_REARM_MS) btnDown[b] = false;
}
// Una nota dalla tastiera MIDI: si vede sui tasti e sul rigo e, con REC acceso, si scrive. Non disegna: si chiama anche durante un ridisegno
static inline void midi(uint8_t note, bool on) {
  if (!active || note > 127) return;
  midiHeld[note] = on;
  if (on && recOn) record(note);
}
// Tocco sul pentagramma: il cursore va su quella colonna
static inline void tapStaff(int x) {
  if (x < COL_X0 || x >= COL_X0 + N_COLS * COL_W) return;
  cursor = (x - COL_X0) / COL_W;
}

// ---- disegno ----
static int colSig[N_COLS], liveSig = -1, btnSig[BT_N];
static uint8_t whiteShown[N_WHITE], blackShown[N_WHITE];
static char infoShown[96];

static void staffLines(int x, int w, uint16_t c) {
  for (int l = 0; l < 5; ++l) { fillRect(x, 44 + l * 8, w, 1, c); fillRect(x, 92 + l * 8, w, 1, c); }
}
static void drawNote(int cx, int note, uint16_t c, bool stem) {
  const int y = staffY(note);
  const float fy = (float)y + 0.5f, fx = (float)cx;
  if (y <= 36) for (int ly = 36; ly >= y; ly -= 8) fillRect(cx - 9, ly, 18, 1, c);
  if (y == Y_C4) fillRect(cx - 9, y, 18, 1, c);
  if (y >= 132) for (int ly = 132; ly <= y; ly += 8) fillRect(cx - 9, ly, 18, 1, c);
  line(fx - 2.6f, fy + 1.0f, fx + 2.6f, fy - 1.0f, 6.6f, c);       // la testa: ovale inclinato
  if (stem) {
    const bool up = y >= 60 && y < 92 ? true : (y >= 108);       // sotto la meta' del rigo la gamba sale, sopra scende
    if (up) line(fx + 5.2f, fy - 1.f, fx + 5.2f, fy - 25.f, 1.3f, c);
    else line(fx - 5.2f, fy + 1.f, fx - 5.2f, fy + 25.f, 1.3f, c);
  }
  if (pcIsSharp(note % 12)) text(cx - 15, y - 7, "#", pv_font_small, c, AL_CENTER);
}
static void drawRest(int cx, uint16_t c) {                   // pausa di semiminima, stilizzata
  static const float P[][2] = {{-2, -11}, {3, -5}, {-1, 0}, {3, 6}, {-3, 4}, {0, 10}};
  for (int i = 0; i < 5; ++i) line((float)cx + P[i][0], 60.f + P[i][1], (float)cx + P[i + 1][0], 60.f + P[i + 1][1], i == 1 || i == 2 ? 3.2f : 1.8f, c);
}
static inline int colSignature(int i) {
  const int note = seq->baseNote(i);
  return ((note + 1) << 4) | (seq->step() == i ? 1 : 0) | (cursor == i ? 2 : 0) | (i < seq->length() ? 4 : 0) | (cursor == i && recOn ? 8 : 0);
}
static void drawCol(int i) {
  const int x = COL_X0 + i * COL_W, cx = x + COL_W / 2 + 3, note = seq->baseNote(i);
  const bool playing = seq->step() == i, isCur = cursor == i, inLen = i < seq->length();
  fillRect(x, 0, COL_W, NOTES_H, playing ? K_PLAY_BG : (isCur ? K_CURSOR_BG : K_BG));
  staffLines(x, COL_W, inLen ? K_LINE : K_LINE_DIM);
  const uint16_t c = playing ? K_PLAY : (!inLen ? K_NOTE_DIM : K_NOTE);
  if (note >= 0) drawNote(cx, note, c, true);
  else if (inLen) drawRest(cx, c);
  if (isCur) fillRect(x + 2, 0, COL_W - 4, 3, recOn ? K_ROOT : K_AMBER);
  char b[4]; snprintf(b, sizeof b, "%d", i + 1);
  text(x + COL_W / 2, 146, b, pv_font_small, playing ? K_PLAY : (isCur ? K_AMBER : (inLen ? K_TEXT : K_LINE_DIM)), AL_CENTER);
}
static void curve(int ox, int oy, const float (*p)[2], int n, float sc, float t, uint16_t c) {       // curva morbida (Catmull-Rom) per i punti dati
  float lx = 0.f, ly = 0.f; bool first = true;
  for (int i = 0; i + 1 < n; ++i) {
    const float* p0 = p[i > 0 ? i - 1 : 0]; const float* p1 = p[i]; const float* p2 = p[i + 1]; const float* p3 = p[i + 2 < n ? i + 2 : n - 1];
    for (int k = 0; k <= 5; ++k) {
      const float u = (float)k / 5.f, u2 = u * u, u3 = u2 * u;
      const float x = 0.5f * (2.f * p1[0] + (p2[0] - p0[0]) * u + (2.f * p0[0] - 5.f * p1[0] + 4.f * p2[0] - p3[0]) * u2 + (3.f * p1[0] - p0[0] - 3.f * p2[0] + p3[0]) * u3);
      const float y = 0.5f * (2.f * p1[1] + (p2[1] - p0[1]) * u + (2.f * p0[1] - 5.f * p1[1] + 4.f * p2[1] - p3[1]) * u2 + (3.f * p1[1] - p0[1] - 3.f * p2[1] + p3[1]) * u3);
      const float px = (float)ox + x * sc, py = (float)oy + y * sc;
      if (!first) line(lx, ly, px, py, t, c);
      lx = px; ly = py; first = false;
    }
  }
}
static void drawClefs() {
  fillRect(0, 0, COL_X0, NOTES_H, K_BG);
  staffLines(10, COL_X0 - 10, K_LINE);
  fillRect(10, 44, 2, 81, K_LINE);                           // la linea che unisce i due righi
  // chiave di violino: gira attorno al rigo del Sol (y = 68)
  static const float TR[][2] = {{1, 5}, {6, 2}, {6, -4}, {1, -8}, {-5, -6}, {-9, 0}, {-8, 7}, {-2, 12}, {6, 12}, {12, 6}, {12, -3}, {7, -13}, {1, -22}, {-1, -32}, {2, -41}, {5, -44}, {7, -37}, {4, -24}, {1, -9}, {4, 12}, {7, 28}, {6, 34}, {1, 37}, {-4, 35}, {-5, 30}, {-1, 28}};
  curve(54, 68, TR, 26, 0.74f, 2.0f, K_NOTE);
  fillCircle(54.f + (-2.f) * 0.74f, 68.f + 29.f * 0.74f, 2.8f, K_NOTE);
  // chiave di basso: parte dal rigo del Fa (y = 100)
  static const float BS[][2] = {{-6, 2}, {-7, -3}, {-3, -7}, {4, -7}, {9, -2}, {9, 6}, {4, 15}, {-3, 21}, {-9, 24}};
  curve(24, 100, BS, 9, 1.f, 2.2f, K_NOTE);
  fillCircle(18.5f, 101.f, 3.4f, K_NOTE);
  fillCircle(38.f, 96.f, 1.9f, K_NOTE);
  fillCircle(38.f, 104.f, 1.9f, K_NOTE);
  text(4, 8, "KEYS", pv_font_big, K_AMBER);
}
static inline int heldNotes(uint8_t* out, int maxN) {
  int n = 0;
  for (int k = 0; k < 128 && n < maxN; ++k) if (touchHeld[k] || midiHeld[k]) out[n++] = (uint8_t)k;
  return n;
}
static void drawLive() {
  uint8_t h[10]; const int n = heldNotes(h, 10);
  fillRect(LIVE_X - 4, 0, LIVE_W + 8, NOTES_H, K_BG);
  fillRect(LIVE_X - 4, 0, 1, NOTES_H, K_LINE_DIM);
  staffLines(LIVE_X, LIVE_W, K_LINE);
  text(LIVE_X + LIVE_W / 2, 8, "NOW", pv_font_small, K_TEXT, AL_CENTER);
  for (int i = 0; i < n; ++i) {
    // le note vicine (a un grado) si sfalsano, come in partitura
    const bool close = i > 0 && abs(staffY(h[i]) - staffY(h[i - 1])) <= 4 && (i & 1);
    drawNote(LIVE_X + LIVE_W / 2 + (close ? 12 : 0), h[i], K_HELD, false);
  }
  char nm[16]; chordName(h, n, nm, sizeof nm);
  text(LIVE_X + LIVE_W / 2, 142, nm, pv_font_big, K_AMBER, AL_CENTER);
}
static inline int keyState(int note) { return (touchHeld[note & 127] || midiHeld[note & 127]) ? 1 : (seq->curNote() == note ? 2 : 0); }
static void drawWhite(int w) {
  const int x = w * WHITE_W, note = keyNote(w), st = keyState(note);
  const uint16_t c1 = st == 1 ? K_HELD : (st == 2 ? K_SEQ : K_WHITE), c2 = st == 1 ? K_HELD2 : (st == 2 ? K_SEQ2 : K_WHITE2);
  fillRect(x + 1, KEY_Y, WHITE_W - 2, KEY_H - 12, c1);
  fillRect(x + 1, LH - 12, WHITE_W - 2, 12, c2);             // il bordo del tasto, in ombra
  fillRect(x, KEY_Y, 1, KEY_H, K_BG);
  fillRect(x + WHITE_W - 1, KEY_Y, 1, KEY_H, K_BG);
  if (inScale(note, scaleKind, scaleRoot)) fillRect(x + 6, LH - 42, WHITE_W - 12, 7, (note - scaleRoot) % 12 == 0 ? K_ROOT : K_SCALE);
  char b[6];
  if (note % 12 == 0) { snprintf(b, sizeof b, "C%d", note / 12 - 1); text(x + WHITE_W / 2, LH - 33, b, pv_font_big, K_BG, AL_CENTER); }
  else text(x + WHITE_W / 2, LH - 30, PC_NAME[note % 12], pv_font_small, K_BLACK2, AL_CENTER);
}
static void drawBlack(int w) {                               // il nero tra il tasto w e il successivo
  const int x = (w + 1) * WHITE_W - BLACK_W / 2, note = keyNote(w) + 1, st = keyState(note);
  const uint16_t c1 = st == 1 ? K_HELD : (st == 2 ? K_SEQ : K_BLACK), c2 = st == 1 ? K_HELD2 : (st == 2 ? K_SEQ2 : K_BLACK2);
  fillRect(x, KEY_Y, BLACK_W, BLACK_H, K_BG);
  fillRect(x + 2, KEY_Y, BLACK_W - 4, BLACK_H - 3, c1);
  fillRect(x + 4, KEY_Y + BLACK_H - 14, BLACK_W - 8, 9, c2); // lo smusso in fondo al tasto
  if (inScale(note, scaleKind, scaleRoot)) fillRect(x + 7, KEY_Y + BLACK_H - 30, BLACK_W - 14, 7, (note - scaleRoot) % 12 == 0 ? K_ROOT : K_SCALE);
}
static inline int btnSignature(int b) {
  switch (b) {
    case BT_REC: return recOn;
    case BT_PLAY: return seq->running();
    case BT_UNDO: return undoBuf.valid;
    case BT_SCALE: return scaleKind;
    case BT_ROOT: return scaleRoot + 1 + (scaleKind != SC_OFF ? 100 : 0);
    default: return 0;
  }
}
static void drawBtn(int b) {
  const int x = BTN_X0 + b * BTN_P;
  uint16_t fill = rgb(0x2A, 0x2A, 0x2A), edge = rgb(0x8C, 0x8C, 0x8C), fg = rgb(0xF2, 0xF2, 0xF2);
  char lab[10]; const char* s = lab;
  switch (b) {
    case BT_REC: s = "REC"; if (recOn) { fill = K_ROOT; edge = rgb(0xFF, 0xFF, 0xFF); } else fg = rgb(0xFF, 0x60, 0x50); break;
    case BT_BACK: s = "<-"; break;
    case BT_REST: s = "REST"; break;
    case BT_CLEAR: s = "CLEAR"; break;
    case BT_UNDO: s = "UNDO"; if (!undoBuf.valid) fg = K_LINE; break;
    case BT_MAGIC: s = "MAGIC"; fill = rgb(0x4A, 0x20, 0x90); edge = rgb(0xC0, 0x90, 0xFF); break;
    case BT_PLAY: if (seq->running()) { s = "STOP"; fill = K_SEQ2; edge = K_PLAY; } else { s = "PLAY"; fg = K_PLAY; } break;
    case BT_SCALE: s = "SCALE"; if (scaleKind != SC_OFF) { fg = K_SCALE; edge = K_SCALE; } break;
    case BT_ROOT: snprintf(lab, sizeof lab, "ROOT %s", PC_NAME[scaleRoot]); if (scaleKind == SC_OFF) fg = K_LINE; break;
    case BT_OCTDN: s = "OCT-"; break;
    case BT_OCTUP: s = "OCT+"; break;
    default: s = "EXIT"; edge = K_AMBER; fg = K_AMBER; break;
  }
  roundRect(x, BTN_Y, BTN_W, BTN_H, 6, 0, fill);
  roundRect(x, BTN_Y, BTN_W, BTN_H, 6, 1.2f, edge);
  text(x + BTN_W / 2, BTN_Y + (BTN_H - pv_font_small.h) / 2, s, pv_font_small, fg, AL_CENTER);
}
static void drawInfo() {
  char b[96], sc[24];
  if (scaleKind == SC_OFF) snprintf(sc, sizeof sc, "NO SCALE"); else snprintf(sc, sizeof sc, "%s %s", PC_NAME[scaleRoot], SCALE_NAME[scaleKind]);
  const int poly = (int)(eng->getParam(pv::P_POLY) * 2.f + 0.5f);
  snprintf(b, sizeof b, "%s  STEP %d/%d   %d BPM   %s   %s   KEYS C%d-D%d", recOn ? "RECORDING" : "PLAY MODE", cursor + 1, seq->length(), (int)(seq->bpm() + 0.5f), sc, poly == 0 ? "MONO" : (poly == 1 ? "UNISON" : "POLY"), base / 12 - 1, base / 12 + 1);
  if (!strcmp(b, infoShown)) return;
  strcpy(infoShown, b);
  fillRect(0, NOTES_H, LW, STAFF_H - NOTES_H, K_BG);
  text(8, NOTES_H + 3, b, pv_font_small, recOn ? rgb(0xFF, 0x70, 0x60) : K_TEXT);
}

// Disegna quello che e' cambiato: da chiamare circa ogni 30 ms
static void frame() {
  if (!active) return;
  for (int i = 0; i < N_COLS; ++i) { const int s = colSignature(i); if (s != colSig[i]) { colSig[i] = s; drawCol(i); } }
  int ls = 0; { unsigned u = 0; for (int k = 0; k < 128; ++k) if (touchHeld[k] || midiHeld[k]) u = u * 31u + (unsigned)k + 1u; ls = (int)u; }   // firma per confronto: senza overflow con segno
  if (ls != liveSig) { liveSig = ls; drawLive(); }
  for (int b = 0; b < BT_N; ++b) { const int s = btnSignature(b); if (s != btnSig[b]) { btnSig[b] = s; drawBtn(b); } }
  drawInfo();
  // tasti: un bianco si ridisegna con i neri che lo sovrastano
  static int lastKeySig = -1;
  const int keySig = (base << 8) ^ (scaleKind << 4) ^ (scaleRoot << 12);
  const bool all = keySig != lastKeySig; lastKeySig = keySig;
  bool redrawBlack[N_WHITE];
  for (int w = 0; w < N_WHITE; ++w) redrawBlack[w] = false;
  for (int w = 0; w < N_WHITE; ++w) {
    const uint8_t st = (uint8_t)keyState(keyNote(w));
    if (all || st != whiteShown[w]) {
      whiteShown[w] = st; drawWhite(w);
      redrawBlack[w] = true; if (w > 0) redrawBlack[w - 1] = true;
    }
  }
  for (int w = 0; w < N_WHITE; ++w) {
    if (!hasBlackAfter(w)) continue;
    const uint8_t st = (uint8_t)keyState(keyNote(w) + 1);
    if (redrawBlack[w] || all || st != blackShown[w]) { blackShown[w] = st; drawBlack(w); }
  }
}
// Tutta la pagina (nota: frame() ridisegna tutto cio' che ha la firma azzerata)
static void drawPage() {
  fillRect(0, 0, LW, LH, K_BG);
  drawClefs();
  for (int i = 0; i < N_COLS; ++i) colSig[i] = -1;
  for (int b = 0; b < BT_N; ++b) btnSig[b] = -1;
  for (int w = 0; w < N_WHITE; ++w) { whiteShown[w] = 255; blackShown[w] = 255; }
  liveSig = -1; infoShown[0] = 0;
  frame();
}
static inline void enter() { active = true; exitReq = false; }
static void leave() {
  active = false;
  for (int k = 0; k < 128; ++k) { if (touchHeld[k]) { touchHeld[k] = false; eng->noteOff((uint8_t)k); } midiHeld[k] = false; }
  for (int b = 0; b < BT_N; ++b) btnDown[b] = false;
}

}  // namespace pvkeys

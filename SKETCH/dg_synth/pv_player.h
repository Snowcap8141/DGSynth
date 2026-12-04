// pv_player.h - Pagina MIDI PLAYER (swipe verso il basso dal pannello): elenco dei file MIDI della SD, riproduzione, esportazione della sequenza.
//
// La musica continua anche uscendo dalla pagina: si puo' tornare al pannello e girare le manopole mentre il brano suona.
// Tutto cio' che tocca la SD (elenco, caricamento, esportazione) gira in un altro task (pv_sd_esp.h): qui si fanno solo richieste e si guarda l'esito, cosi' l'interfaccia non si ferma mai.
// Si esce con EXIT, oppure con uno swipe verso l'alto partito fuori dall'elenco (sull'elenco il dito fa scorrere le righe).
// Indipendente dall'hardware: si prova su PC.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pv_gfx.h"
#include "pv_dsp.h"
#include "pv_seq.h"
#include "pv_midifile.h"
#include "pv_drums.h"

namespace pvplay {
using namespace pvg;

struct Entry { char name[120]; bool dir; };
enum { SD_WAIT = 0, SD_OK, SD_NONE, SD_OFF };                // stato della SD: si aspetta il WiFi / montata / assente / spenta (avvio pulito)
enum { EXP_MID = 1, EXP_WAV = 2, EXP_CSV = 4, EXP_SYX = 8, EXP_ALL = 15 };
struct Hooks {
  int (*sdState)();
  void (*requestList)(const char* path);                     // "/midi": prepara l'elenco (in un altro task)
  bool (*listBusy)();
  uint32_t (*listGen)();                                     // cresce a ogni elenco pronto
  const Entry* (*listItems)(int* n);                         // da leggere solo se listBusy() e' falso
  bool (*takeDirty)();                                       // i file sono cambiati (file manager, esportazione): l'elenco va riletto
  bool (*requestLoad)(const char* path);
  bool (*loadBusy)();
  int (*takeLoaded)(pvmf::Song* s);                          // -1 = niente di nuovo, altrimenti un pvmf::ParseResult (o 100 = file illeggibile)
  void (*freeSong)(pvmf::Song* s);
  bool (*requestExport)(const pvmf::SeqSnap& s, int mask, int loops);
  bool (*exportBusy)();
  const char* (*exportStatus)();
  void (*webAddr)(char* out, size_t n);
};

// ---- geometria ----
static const int HEAD_H = 40, LIST_Y = 44, ROW_H = 44, ROWS = 6, LIST_X = 4, LIST_W = 472, LIST_HT = ROWS * ROW_H;
static const int INFO_X = 484, INFO_W = 312;
static const int BAR_Y = 314, BAR_H = 22;
static const int TR_Y = 342, TR_H = 54, TR_X0 = 4, TR_P = 88, TR_W = 86;
static const int EX_Y = 402, EX_H = 42, EX_X0 = 4, EX_P = 98, EX_W = 94;
static const int MSG_Y = 454;
enum { B_PREV = 0, B_PLAY, B_STOP, B_NEXT, B_LOOP, B_SLOW, B_FAST, B_DRUM, B_POLY, TR_N };
enum { X_MID = 0, X_WAV, X_CSV, X_SYX, X_ALL, X_LOOPS, X_NOFX, EX_N };
enum { L_OFF = 0, L_ONE, L_ALL };

static constexpr uint16_t PC_BG = rgb(0, 0, 0), PC_ROW = rgb(0x12, 0x12, 0x14), PC_ROW2 = rgb(0x1A, 0x1A, 0x1E), PC_SEL = rgb(0x38, 0x26, 0x06), PC_LINE = rgb(0x48, 0x48, 0x50);
static constexpr uint16_t PC_TEXT = rgb(0xE8, 0xE6, 0xDF), PC_DIM = rgb(0x8D, 0x8D, 0x86), PC_AMBER = rgb(0xFF, 0xB0, 0x20), PC_GREEN = rgb(0x30, 0xE6, 0x90), PC_GREEN2 = rgb(0x14, 0x90, 0x58), PC_RED = rgb(0xFF, 0x60, 0x50), PC_BLUE = rgb(0x30, 0x90, 0xE8);

// ---- stato ----
static pv::Engine* eng = nullptr;
static pvs::Sequencer* seq = nullptr;
static const bool* langIt = nullptr;
static const Hooks* hooks = nullptr;
static pvmf::Player player;
static bool active = false, exitReq = false;
static char curDir[200] = "/midi";
static int sel = 0, top = 0, loopMode = L_OFF, exportLoops = 1;
static char playName[120] = "", playDir[200] = "";           // il file in riproduzione
static char message[80] = "";
static bool listWanted = false;
// Tasto NO FX: il brano suona senza chorus, flanger, eco e riverbero. Non tocca i parametri del preset: li ignora solo il task audio, e solo mentre il brano suona (il pannello resta con i suoi effetti)
static bool noFx = false;
static volatile bool dryNow = false;                         // lo scrive service() (task di controllo), lo legge il task audio

static inline const char* T(const char* en, const char* it) { return (langIt && *langIt) ? it : en; }
static inline void setMessage(const char* m) { strncpy(message, m, sizeof message - 1); message[sizeof message - 1] = 0; }
static inline void begin(pv::Engine* e, pvs::Sequencer* s, const bool* it) { eng = e; seq = s; langIt = it; player.begin(e); player.setDrumFn(pvdrum::trigger); }
// Il lettore parte in POLY: un file MIDI ha accordi, in MONO suonerebbe una nota alla volta. E' il parametro VOICES del preset: il valore di prima si rimette
// quando si esce dalla pagina e il brano e' fermo, cosi' il suono del pannello non cambia. Se dalla pagina si sceglie un altro modo col tasto, resta quello.
static bool polyHeld = false;
static float polyBefore = 0.f;
static void polyTake() { if (!polyHeld) { polyBefore = eng->getParam(pv::P_POLY); polyHeld = true; } eng->setParam(pv::P_POLY, 1.f); }
static void polyGiveBack() { if (polyHeld) { polyHeld = false; if (eng->getParam(pv::P_POLY) > 0.75f) eng->setParam(pv::P_POLY, polyBefore); } }
static inline void setHooks(const Hooks* h) { hooks = h; }
static inline void tick(uint32_t now) { player.tick(now); }  // anche durante i ridisegni (vedi drawPump)
static inline bool inList(int x, int y) { return x >= LIST_X && x < LIST_X + LIST_W && y >= LIST_Y && y < LIST_Y + LIST_HT; }

static inline const Entry* items(int* n) {
  *n = 0;
  if (!hooks || hooks->listBusy()) return nullptr;
  return hooks->listItems(n);
}
static void askList() { if (hooks) { hooks->requestList(curDir); listWanted = false; } }
static void keepVisible(int n) {
  if (sel < 0) sel = 0;
  if (sel >= n) sel = n > 0 ? n - 1 : 0;
  if (sel < top) top = sel;
  if (sel >= top + ROWS) top = sel - ROWS + 1;
  if (top > n - ROWS) top = n - ROWS;
  if (top < 0) top = 0;
}
static void pathJoin(char* out, size_t sz, const char* dir, const char* name) { snprintf(out, sz, "%s%s%s", dir, strcmp(dir, "/") ? "/" : "", name); }
static void openFile(const char* name) {
  if (!hooks) return;
  char p[330];
  pathJoin(p, sizeof p, curDir, name);
  if (hooks->requestLoad(p)) {
    strncpy(playName, name, sizeof playName - 1); playName[sizeof playName - 1] = 0;
    strncpy(playDir, curDir, sizeof playDir - 1); playDir[sizeof playDir - 1] = 0;
    setMessage(T("LOADING...", "CARICAMENTO..."));
  }
}
static void openEntry(int i, uint32_t) {
  int n; const Entry* it = items(&n);
  if (!it || i < 0 || i >= n) return;
  if (!it[i].dir) { sel = i; openFile(it[i].name); return; }
  if (!strcmp(it[i].name, "..")) {
    char* s = strrchr(curDir, '/');
    if (s && s != curDir) *s = 0; else strcpy(curDir, "/");
  } else {
    char p[330]; pathJoin(p, sizeof p, curDir, it[i].name);
    if (strlen(p) >= sizeof curDir) { setMessage(T("PATH TOO LONG", "PERCORSO TROPPO LUNGO")); return; }
    strcpy(curDir, p);
  }
  sel = 0; top = 0;
  askList();
}
// Il file musicale piu' vicino nella direzione data: si parte dal file in riproduzione, altrimenti dalla riga selezionata
static void stepFile(int dir) {
  int n; const Entry* it = items(&n);
  if (!it || n == 0) return;
  int from = sel;
  if (!strcmp(playDir, curDir)) for (int i = 0; i < n; ++i) if (!it[i].dir && !strcmp(it[i].name, playName)) { from = i; break; }
  for (int k = 1; k <= n; ++k) {
    const int i = ((from + dir * k) % n + n) % n;
    if (!it[i].dir) { sel = i; keepVisible(n); openFile(it[i].name); return; }
  }
}

static int seqNotes() { int c = 0; for (int i = 0; i < seq->length(); ++i) if (!seq->isRest(i)) ++c; return c; }
static void startExport(int mask) {
  if (!hooks) return;
  if (seqNotes() == 0) { setMessage(T("THE SEQUENCE IS EMPTY: NOTHING TO EXPORT", "LA SEQUENZA E' VUOTA: NIENTE DA ESPORTARE")); return; }
  if (hooks->sdState() != SD_OK) { setMessage(T("NO SD CARD", "SD ASSENTE")); return; }
  pvmf::SeqSnap s;
  s.len = seq->length(); s.stepMs = seq->stepMs();
  for (int i = 0; i < 16; ++i) s.note[i] = i < s.len ? seq->baseNote(i) : -1;
  if (!hooks->requestExport(s, mask, exportLoops)) setMessage(T("AN EXPORT IS ALREADY RUNNING", "ESPORTAZIONE GIA' IN CORSO"));
  else message[0] = 0;
}

static void pressTransport(int b, uint32_t now) {
  switch (b) {
    case B_PREV: stepFile(-1); break;
    case B_NEXT: stepFile(+1); break;
    case B_PLAY: if (player.playing()) player.pause(); else if (player.loaded()) player.play(now); else openEntry(sel, now); break;
    case B_STOP: player.stop(); break;
    case B_LOOP: loopMode = (loopMode + 1) % 3; break;
    case B_SLOW: if (player.speed > 50) player.speed -= 10; break;
    case B_FAST: if (player.speed < 200) player.speed += 10; break;
    case B_DRUM: player.setDrums(!player.drums); break;
    case B_POLY: {                                           // MONO -> UNISON -> POLY: e' il parametro del preset, come il selettore VOICES del pannello
      const int m = (int)(eng->getParam(pv::P_POLY) * 2.f + 0.5f);
      polyHeld = false;                                      // scelta a mano: non si rimette piu' il valore di prima
      eng->setParam(pv::P_POLY, (float)((m + 1) % 3) * 0.5f);
      break;
    }
    default: break;
  }
}
static void pressExport(int b) {
  switch (b) {
    case X_MID: startExport(EXP_MID); break;
    case X_WAV: startExport(EXP_WAV); break;
    case X_CSV: startExport(EXP_CSV); break;
    case X_SYX: startExport(EXP_SYX); break;
    case X_ALL: startExport(EXP_ALL); break;
    case X_LOOPS: exportLoops = exportLoops >= 8 ? 1 : exportLoops * 2; break;
    case X_NOFX: noFx = !noFx; break;
    default: break;
  }
}

// ---- tocco ----
enum { PK_NONE = 0, PK_LIST, PK_TRANS, PK_EXPORT, PK_BAR, PK_EXIT };
static int pressKind = PK_NONE, pressIdx = 0, pressX = 0, pressY = 0, pressTop = 0;
static bool pressScrolled = false;
static const int TAP_MOVE = 14, EXIT_X = 722, EXIT_W = 74;

static void press(int x, int y) {
  pressX = x; pressY = y; pressTop = top; pressScrolled = false; pressKind = PK_NONE;
  if (x >= EXIT_X && y < HEAD_H) pressKind = PK_EXIT;
  else if (inList(x, y)) { pressKind = PK_LIST; pressIdx = top + (y - LIST_Y) / ROW_H; }
  else if (y >= BAR_Y - 4 && y < BAR_Y + BAR_H + 4) pressKind = PK_BAR;
  else if (y >= TR_Y && y < TR_Y + TR_H && x >= TR_X0) { const int b = (x - TR_X0) / TR_P; if (b < TR_N) { pressKind = PK_TRANS; pressIdx = b; } }
  else if (y >= EX_Y && y < EX_Y + EX_H && x >= EX_X0) { const int b = (x - EX_X0) / EX_P; if (b < EX_N) { pressKind = PK_EXPORT; pressIdx = b; } }
}
static void move(int x, int y) {
  (void)x;
  if (pressKind != PK_LIST) return;
  if (abs(y - pressY) > TAP_MOVE) pressScrolled = true;
  if (!pressScrolled) return;
  int n; if (!items(&n)) return;
  int t = pressTop + (pressY - y) / ROW_H;
  if (t > n - ROWS) t = n - ROWS;
  if (t < 0) t = 0;
  top = t;
}
static void release(int x, int y, uint32_t now) {
  const int k = pressKind; pressKind = PK_NONE;
  if (k == PK_NONE) return;
  if (k == PK_LIST) { if (!pressScrolled) openEntry(pressIdx, now); return; }
  if (abs(x - pressX) > 40 || abs(y - pressY) > 40) return;  // il dito si e' spostato: era uno swipe
  if (k == PK_EXIT) exitReq = true;
  else if (k == PK_TRANS) pressTransport(pressIdx, now);
  else if (k == PK_EXPORT) pressExport(pressIdx);
  else if (k == PK_BAR && player.loaded()) {
    int px = x - LIST_X; const int w = LW - 2 * LIST_X;
    px = px < 0 ? 0 : (px > w ? w : px);
    player.seek((uint32_t)((uint64_t)player.song().durMs * (uint32_t)px / (uint32_t)w));
  }
}
// encoder: scorre l'elenco; pulsante: apre la riga; pressione lunga: torna al pannello
static void encoder(int det) { int n; if (!items(&n)) return; sel += det; keepVisible(n); }
static void button(bool longPress, uint32_t now) { if (longPress) exitReq = true; else openEntry(sel, now); }

// Lavoro di fondo, anche con la pagina chiusa: brano caricato, fine del brano, elenco da rileggere. Non disegna.
static void service(uint32_t now) {
  dryNow = noFx && player.playing();
  if (!hooks) return;
  pvmf::Song s;
  const int r = hooks->takeLoaded(&s);
  if (r == pvmf::PR_OK) {
    pvmf::Song old = player.song();
    player.setSong(s);
    hooks->freeSong(&old);
    player.play(now);
    message[0] = 0;
  } else if (r >= 0) {
    setMessage(r == pvmf::PR_NOT_MIDI ? T("NOT A MIDI FILE", "NON E' UN FILE MIDI") : (r == pvmf::PR_NO_NOTES ? T("THE FILE HAS NO NOTES", "IL FILE NON HA NOTE") : (r == pvmf::PR_NO_MEMORY ? T("FILE TOO BIG: NOT ENOUGH MEMORY", "FILE TROPPO GRANDE: MEMORIA INSUFFICIENTE") : T("CANNOT READ THE FILE", "FILE ILLEGGIBILE"))));
  }
  if (player.takeEnded()) {
    if (loopMode == L_ONE) { player.seek(0); player.play(now); }
    else if (loopMode == L_ALL) stepFile(+1);
    else player.seek(0);
  }
  if (hooks->takeDirty()) listWanted = true;
  if (listWanted && active) askList();
  if (!active && polyHeld && !player.playing() && !hooks->loadBusy()) polyGiveBack();
}

// ---- disegno ----
static uint32_t listSig = 0xFFFFFFFFu, trSig[TR_N], exSig[EX_N], infoSig = 0xFFFFFFFFu;
static int barShown = -1;
static char msgShown[100], headShown[80];
static int sdShown = -1;

static inline uint32_t hashStr(uint32_t h, const char* s) { while (*s) h = h * 31u + (uint8_t)*s++; return h; }
static void clipText(char* out, size_t cap, const char* s, int maxChars) {
  const int len = (int)strlen(s);
  if (len <= maxChars) { snprintf(out, cap, "%s", s); return; }
  snprintf(out, cap, "%.*s..", maxChars - 2, s);
}
static void drawList() {
  int n = 0; const Entry* it = items(&n);
  const int sd = hooks ? hooks->sdState() : SD_NONE;
  fillRect(LIST_X, LIST_Y, LIST_W, LIST_HT, PC_BG);
  if (!hooks || !it || sd != SD_OK || n == 0) {
    const char* m = sd == SD_WAIT ? T("STARTING THE SD CARD...", "AVVIO DELLA SD...") : (sd == SD_OFF ? T("SD OFF (SAFE START)", "SD SPENTA (AVVIO PULITO)") : (sd == SD_NONE ? T("NO SD CARD: INSERT IT, THEN REOPEN THIS PAGE", "SD ASSENTE: INSERISCILA E RIAPRI LA PAGINA") : (!it ? T("READING...", "LETTURA...") : T("NO MIDI FILES IN THIS FOLDER", "NESSUN FILE MIDI IN QUESTA CARTELLA"))));
    text(LIST_X + LIST_W / 2, LIST_Y + LIST_HT / 2 - 7, m, pv_font_small, PC_DIM, AL_CENTER);
    if (sd == SD_OK && it && n == 0) text(LIST_X + LIST_W / 2, LIST_Y + LIST_HT / 2 + 14, T("COPY THEM IN /midi, ALSO VIA WIFI", "COPIALI IN /midi, ANCHE VIA WIFI"), pv_font_small, PC_DIM, AL_CENTER);
    return;
  }
  const bool sameDir = !strcmp(playDir, curDir);
  for (int r = 0; r < ROWS && top + r < n; ++r) {
    const int i = top + r, y = LIST_Y + r * ROW_H;
    const Entry& e = it[i];
    const bool cur = sameDir && !e.dir && player.loaded() && !strcmp(e.name, playName);
    fillRect(LIST_X, y, LIST_W - 8, ROW_H - 2, i == sel ? PC_SEL : (r & 1 ? PC_ROW2 : PC_ROW));
    if (cur) fillRect(LIST_X, y, 5, ROW_H - 2, PC_GREEN);
    char b[64]; clipText(b, sizeof b, e.name, 43);
    if (e.dir) { char d[70]; snprintf(d, sizeof d, "[%s]", b); text(LIST_X + 12, y + 11, d, pv_font_big, PC_AMBER); }
    else text(LIST_X + 12, y + 11, b, pv_font_big, cur ? PC_GREEN : PC_TEXT);
  }
  if (n > ROWS) {                                            // barra di scorrimento
    const int h = LIST_HT * ROWS / n < 24 ? 24 : LIST_HT * ROWS / n;
    fillRect(LIST_X + LIST_W - 5, LIST_Y, 4, LIST_HT, PC_ROW2);
    fillRect(LIST_X + LIST_W - 5, LIST_Y + (LIST_HT - h) * top / (n - ROWS), 4, h, PC_LINE);
  }
}
static void fmtTime(char* o, size_t n, uint32_t ms) { const uint32_t s = ms / 1000u; snprintf(o, n, "%02u:%02u", (unsigned)(s / 60), (unsigned)(s % 60)); }
static void drawInfo() {
  const pvmf::Song& s = player.song();
  fillRect(INFO_X, LIST_Y, INFO_W, LIST_HT, PC_BG);
  fillRect(INFO_X - 4, LIST_Y, 1, LIST_HT, PC_LINE);
  int y = LIST_Y + 2;
  char b[96];
  if (!player.loaded()) {
    text(INFO_X, y, T("NO SONG LOADED", "NESSUN BRANO"), pv_font_big, PC_DIM);
    y += 28;
    text(INFO_X, y, T("TOUCH A FILE TO PLAY IT", "TOCCA UN FILE PER SUONARLO"), pv_font_small, PC_DIM);
    y += 22;
  } else {
    const char* t = s.title[0] ? s.title : playName;
    char l1[32]; strncpy(l1, t, 30); l1[30] = 0;
    text(INFO_X, y, l1, pv_font_big, PC_AMBER);
    y += 24;
    if (strlen(t) > 30) { char l2[32]; clipText(l2, sizeof l2, t + 30, 30); text(INFO_X, y, l2, pv_font_big, PC_AMBER); }
    y += 26;
    char a[12], c[12];
    fmtTime(a, sizeof a, player.posMs()); fmtTime(c, sizeof c, s.durMs);
    snprintf(b, sizeof b, "%s / %s", a, c);
    text(INFO_X, y, b, pv_font_big, player.playing() ? PC_GREEN : PC_TEXT);
    y += 28;
    snprintf(b, sizeof b, "%d BPM   %u NOTES", (int)s.bpm, (unsigned)s.notes);
    text(INFO_X, y, b, pv_font_small, PC_TEXT);
    y += 18;
    char ch[44] = "CH"; size_t k = 2;
    for (int c2 = 0; c2 < 16 && k + 4 < sizeof ch; ++c2) if (s.chanMask & (1u << c2)) k += (size_t)snprintf(ch + k, sizeof ch - k, " %d", c2 + 1);
    text(INFO_X, y, ch, pv_font_small, PC_DIM);
    y += 18;
    if ((s.chanMask & (1u << 9)) && !player.drums) { text(INFO_X, y, T("CH 10 (DRUMS) IS SILENT: SEE DRUMS", "CAN. 10 (BATTERIA) MUTO: VEDI DRUMS"), pv_font_small, PC_DIM); }
    y += 18;
  }
  const int mode = (int)(eng->getParam(pv::P_POLY) * 2.f + 0.5f);
  if (mode == 2) snprintf(b, sizeof b, "SYNTH: POLY");
  else snprintf(b, sizeof b, "%s", mode == 0 ? T("MONO: ONE NOTE AT A TIME. PRESS POLY", "MONO: UNA NOTA ALLA VOLTA. PREMI POLY") : T("UNISON: ONE NOTE AT A TIME. PRESS POLY", "UNISON: UNA NOTA ALLA VOLTA. PREMI POLY"));
  text(INFO_X, LIST_Y + 218, b, pv_font_small, mode == 2 ? PC_GREEN : PC_RED);
  snprintf(b, sizeof b, T("SEQUENCE: %d STEPS  %d NOTES  %d BPM", "SEQUENZA: %d PASSI  %d NOTE  %d BPM"), seq->length(), seqNotes(), (int)(seq->bpm() + 0.5f));
  text(INFO_X, LIST_Y + 240, b, pv_font_small, PC_BLUE);
}
static void drawButton(int x, int y, int w, int h, const char* s, uint16_t fill, uint16_t edge, uint16_t fg, const PvFont& f) {
  roundRect(x, y, w, h, 6, 0, fill);
  roundRect(x, y, w, h, 6, 1.2f, edge);
  text(x + w / 2, y + (h - f.h) / 2, s, f, fg, AL_CENTER);
}
static inline uint32_t trSignature(int b) {
  switch (b) {
    case B_PLAY: return player.playing() ? 1u : 0u;
    case B_LOOP: return (uint32_t)loopMode;
    case B_SLOW: case B_FAST: return (uint32_t)player.speed;
    case B_DRUM: return player.drums ? 1u : 0u;
    case B_POLY: return (uint32_t)(eng->getParam(pv::P_POLY) * 2.f + 0.5f);
    default: return 0;
  }
}
static void drawTr(int b) {
  const int x = TR_X0 + b * TR_P;
  uint16_t fill = rgb(0x2A, 0x2A, 0x2A), edge = rgb(0x8C, 0x8C, 0x8C), fg = rgb(0xF2, 0xF2, 0xF2);
  char lab[12]; const char* s = lab;
  switch (b) {
    case B_PREV: s = "|<"; break;
    case B_NEXT: s = ">|"; break;
    case B_STOP: s = "STOP"; break;
    case B_PLAY: s = player.playing() ? "PAUSE" : "PLAY"; break;
    case B_LOOP: s = loopMode == L_OFF ? "LOOP OFF" : (loopMode == L_ONE ? "LOOP 1" : "LOOP ALL"); if (loopMode != L_OFF) { fg = PC_AMBER; edge = PC_AMBER; } break;
    case B_SLOW: snprintf(lab, sizeof lab, "- %d%%", player.speed); break;
    case B_FAST: snprintf(lab, sizeof lab, "+ %d%%", player.speed); break;
    case B_DRUM: s = "DRUMS"; if (player.drums) { fg = PC_AMBER; edge = PC_AMBER; } else fg = PC_DIM; break;
    default: { const int m = trSignature(B_POLY); s = m == 2 ? "POLY" : (m == 1 ? "UNISON" : "MONO"); if (m == 2) { fg = PC_GREEN; edge = PC_GREEN; } else { fg = PC_RED; edge = PC_RED; } break; }
  }
  drawButton(x, TR_Y, TR_W, TR_H, s, fill, edge, fg, b == B_LOOP ? pv_font_small : pv_font_big);
}
static void drawEx(int b) {
  const int x = EX_X0 + b * EX_P;
  uint16_t fill = rgb(0x1C, 0x24, 0x34), edge = PC_BLUE, fg = rgb(0xF2, 0xF2, 0xF2);
  static const char* const N[5] = {"SAVE MID", "SAVE WAV", "SAVE CSV", "SAVE SYX", "SAVE ALL"};
  char lab[14]; const char* s = lab;
  if (b < X_LOOPS) s = N[b];
  else if (b == X_NOFX) { s = "NO FX"; fill = rgb(0x2A, 0x2A, 0x2A); edge = noFx ? PC_AMBER : rgb(0x8C, 0x8C, 0x8C); fg = noFx ? PC_AMBER : PC_DIM; }   // come DRUMS: ambra = acceso
  else { snprintf(lab, sizeof lab, T("LOOPS x%d", "GIRI x%d"), exportLoops); fill = rgb(0x2A, 0x2A, 0x2A); edge = rgb(0x8C, 0x8C, 0x8C); }
  if (b == X_ALL) { fill = rgb(0x4A, 0x20, 0x90); edge = rgb(0xC0, 0x90, 0xFF); }
  drawButton(x, EX_Y, EX_W, EX_H, s, fill, edge, fg, pv_font_small);
}
static void drawHeader() {
  char addr[60] = "", path[40], line[80];
  if (hooks) hooks->webAddr(addr, sizeof addr);
  clipText(path, sizeof path, curDir, 30);
  snprintf(line, sizeof line, "%s|%s", path, addr);
  if (!strcmp(line, headShown)) return;
  strcpy(headShown, line);
  fillRect(130, 0, EXIT_X - 134, HEAD_H, PC_BG);
  text(136, 13, path, pv_font_small, PC_TEXT);
  if (addr[0]) text(EXIT_X - 8, 13, addr, pv_font_small, PC_BLUE, AL_RIGHT);
}

// Disegna quello che e' cambiato: circa ogni 30 ms
static void frame() {
  if (!active || !hooks) return;
  const int sd = hooks->sdState();
  if (sd != sdShown) { if (sd == SD_OK) listWanted = true; sdShown = sd; listSig ^= 1u; }
  if (listWanted && sd == SD_OK) askList();
  int n = 0; items(&n);
  keepVisible(n);
  uint32_t ls = hashStr((uint32_t)top * 1009u + (uint32_t)sel * 31u + (uint32_t)n, playName);
  ls = ls * 31u + hooks->listGen() + (hooks->listBusy() ? 77u : 0u) + (player.loaded() ? 5u : 0u) + (uint32_t)sd * 13u;
  if (ls != listSig) { listSig = ls; drawList(); }
  uint32_t is = hashStr(player.song().notes + player.song().durMs, playName);
  is = is * 31u + player.posMs() / 1000u * 7u + (player.playing() ? 3u : 0u) + (player.loaded() ? 5u : 0u) + (player.drums ? 11u : 0u);
  is = is * 31u + (uint32_t)(eng->getParam(pv::P_POLY) * 2.f + 0.5f) + (uint32_t)seqNotes() * 101u + (uint32_t)seq->length() * 1009u + seq->stepMs() * 17u + ((langIt && *langIt) ? 1u : 0u);
  if (is != infoSig) { infoSig = is; drawInfo(); }
  const int w = LW - 2 * LIST_X;
  const int bar = player.loaded() && player.song().durMs ? (int)((uint64_t)player.posMs() * (uint32_t)w / player.song().durMs) : 0;
  if (bar != barShown) {
    fillRect(LIST_X, BAR_Y, w, BAR_H, PC_ROW2);
    if (bar > 0) fillRect(LIST_X, BAR_Y, bar > w ? w : bar, BAR_H, player.playing() ? PC_GREEN2 : PC_LINE);
    barShown = bar;
  }
  for (int b = 0; b < TR_N; ++b) { const uint32_t s = trSignature(b) + 1u; if (s != trSig[b]) { trSig[b] = s; drawTr(b); } }
  for (int b = 0; b < EX_N; ++b) { const uint32_t s = (b == X_LOOPS ? (uint32_t)exportLoops : (b == X_NOFX && noFx ? 1u : 0u)) + 1u; if (s != exSig[b]) { exSig[b] = s; drawEx(b); } }
  drawHeader();
  const char* m = message[0] ? message : hooks->exportStatus();
  if (strcmp(m, msgShown)) {
    strncpy(msgShown, m, sizeof msgShown - 1); msgShown[sizeof msgShown - 1] = 0;
    fillRect(0, MSG_Y - 4, LW, LH - MSG_Y + 4, PC_BG);
    text(8, MSG_Y, msgShown, pv_font_big, PC_AMBER);
  }
}
static void drawPage() {
  fillRect(0, 0, LW, LH, PC_BG);
  text(8, 9, "MIDI PLAYER", pv_font_big, PC_AMBER);
  drawButton(EXIT_X, 4, EXIT_W, HEAD_H - 8, "EXIT", rgb(0x2A, 0x2A, 0x2A), PC_AMBER, PC_AMBER, pv_font_small);
  listSig ^= 0x5A5A5A5Au; infoSig ^= 0x5A5A5A5Au;
  for (int b = 0; b < TR_N; ++b) trSig[b] = 0;
  for (int b = 0; b < EX_N; ++b) exSig[b] = 0;
  barShown = -1; msgShown[0] = 1; msgShown[1] = 0; headShown[0] = 0; sdShown = -1;
  frame();
}
static inline void enter() { active = true; exitReq = false; pressKind = PK_NONE; listWanted = true; polyTake(); }
static inline void leave() { active = false; pressKind = PK_NONE; }   // la musica continua

}  // namespace pvplay

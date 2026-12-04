// pv_bootguard.h - Protezione contro i riavvii a catena all'accensione (logica pura, si prova su PC).
//
// Una scheda che si riavvia di continuo non lascia vedere niente (la porta USB e' del MIDI, il monitor seriale non c'e'). Qui si tiene, in una memoria
// che sopravvive ai riavvii per crash (RTC_NOINIT), a che punto dell'avvio si era arrivati e quanti avvii di seguito sono finiti male. Con questo:
//  - dopo due crash di fila si parte in modo ridotto (livello 1: avvio sicuro = niente ultimo suono, niente WiFi, schermo meno luminoso; livello 2:
//    anche senza memoria dei preset; livello 3: solo audio e MIDI, senza schermo), cosi' il sintetizzatore suona comunque e si capisce CHI crasha;
//  - se i crash capitano di fila proprio mentre si legge la memoria dei preset, la memoria viene cancellata e rifatta (una sola volta);
//  - dopo un crash la scheda lo dice a suon di bip: prima il motivo (1 = alimentazione, 2 = crash, 3 = watchdog interrupt, 4 = watchdog task,
//    5 = altro watchdog), poi, dopo una pausa, il punto dell'avvio (1..9, vedi Stage).
#pragma once
#include <stdint.h>

namespace pvboot {

static const uint32_t MAGIC = 0xB007C0DEu;

// Punti dell'avvio (il numero e' quello che si conta nei bip)
enum Stage : uint8_t { ST_NONE = 0, ST_START = 1, ST_DSP = 2, ST_AUDIO = 3, ST_DISPLAY = 4, ST_STORAGE = 5, ST_PRESETS = 6, ST_PANEL = 7, ST_TOUCH_USB = 8, ST_RUNNING = 9, ST_N = 10 };
static const char* const STAGE_NAMES[ST_N] = {"-", "START", "DSP + EFFECTS", "AUDIO HARDWARE", "DISPLAY", "PRESET STORAGE", "FACTORY PRESETS", "PANEL + LAST SOUND", "TOUCH + USB MIDI", "RUNNING"};
static inline bool storageStage(uint8_t s) { return s == ST_STORAGE || s == ST_PRESETS || s == ST_PANEL; }

struct State {
  uint32_t magic;
  uint32_t tries;                    // avvii di fila non ancora confermati riusciti (compreso quello in corso)
  uint32_t storageCrashes;           // crash di fila avvenuti mentre si leggeva la memoria dei preset
  uint8_t stage;                     // ultimo punto raggiunto
  uint8_t autoWiped;                 // la memoria dei preset e' gia' stata cancellata in questa serie di crash
  uint8_t lastCrash;                 // punto dell'avvio in cui e' avvenuto l'ultimo crash della serie (0 = nessuno)
  uint8_t pad;
};

// Livello massimo di avvio ridotto che ha senso per un crash avvenuto in un certo punto: togliere lo schermo non puo' risolvere un crash del WiFi, ne' togliere la memoria
// dei preset uno del display. Un crash dopo l'avvio dell'interfaccia (TOUCH_USB, RUNNING) non toglie mai lo schermo: al massimo si parte in avvio sicuro (niente WiFi).
static inline int maxLevelFor(uint8_t stage) {
  if (stage == ST_DISPLAY) return 3;                          // il display: senza schermo si va avanti con solo audio e MIDI
  if (storageStage(stage)) return 2;                          // la memoria dei preset: si puo' saltare
  return 1;                                                   // START, DSP, AUDIO, TOUCH_USB, RUNNING: avvio sicuro (niente WiFi, niente ultimo suono, schermo meno luminoso)
}

// Motivi di reset di esp_reset_reason() che contano come "l'avvio e' andato male"
static inline bool isCrashReason(int espReason) { return espReason == 4 || espReason == 5 || espReason == 6 || espReason == 7 || espReason == 9; }
// Codice dei bip per il motivo: 1 alimentazione, 2 crash, 3 watchdog interrupt, 4 watchdog task, 5 altro watchdog (0 = non e' un crash)
static inline int beepReason(int espReason) { return espReason == 9 ? 1 : espReason == 4 ? 2 : espReason == 5 ? 3 : espReason == 6 ? 4 : espReason == 7 ? 5 : 0; }

struct Decision {
  int level;                         // 0 normale, 1 avvio sicuro, 2 anche senza preset, 3 solo audio
  bool crashed;                      // l'avvio precedente e' finito in un crash
  uint8_t lastStage;                 // dove si trovava
  int beepReason;                    // codice del motivo (0 = niente da segnalare)
  bool wipeStorage;                  // va cancellata e rifatta la memoria dei preset
};

// Da chiamare per prima cosa in setup(). crashReset = motivo del reset e' uno di quelli di isCrashReason().
static inline Decision decide(State& s, bool crashReset, int espReason) {
  Decision d = {0, false, 0, 0, false};
  if (s.magic != MAGIC) { s.magic = MAGIC; s.tries = 0; s.storageCrashes = 0; s.stage = 0; s.autoWiped = 0; s.lastCrash = 0; }
  if (!crashReset) {                                           // accensione, riavvio voluto (caricamento dall'IDE...): si riparte da zero
    s.tries = 0; s.storageCrashes = 0; s.autoWiped = 0; s.stage = 0; s.lastCrash = 0;
  } else {
    d.crashed = true; d.lastStage = s.stage; d.beepReason = beepReason(espReason);
    // Un crash piu' avanti nell'avvio dell'ultimo vuol dire che il problema di prima e' stato superato (es. la memoria dei preset rifatta): e' un problema nuovo e la
    // serie ricomincia da capo, invece di proseguire verso i livelli piu' drastici (prima si finiva senza schermo per un crash che con lo schermo non c'entrava).
    const bool sameGroup = storageStage(s.stage) && storageStage(s.lastCrash);               // mount, preset di fabbrica e ultimo suono sono un gruppo solo: passare dall'uno all'altro non e' un progresso
    if (s.lastCrash != 0 && s.stage > s.lastCrash && !sameGroup) { s.tries = 1; s.storageCrashes = 0; s.autoWiped = 0; }
    s.lastCrash = s.stage;
    if (storageStage(s.stage)) ++s.storageCrashes; else s.storageCrashes = 0;
  }
  const uint32_t previous = s.tries;                           // avvii precedenti finiti male di fila
  s.tries = previous + 1;
  d.level = previous <= 1 ? 0 : (previous == 2 ? 1 : (previous == 3 ? 2 : 3));
  if (d.crashed) { const int cap = maxLevelFor(d.lastStage); if (d.level > cap) d.level = cap; }
  if (s.storageCrashes >= 3 && !s.autoWiped) { d.wipeStorage = true; s.autoWiped = 1; if (d.level > 1) d.level = 1; }   // tre crash di fila leggendo i preset: si rifa la memoria e si riprova (in avvio sicuro)
  s.stage = ST_START;
  return d;
}
static inline void mark(State& s, uint8_t stage) { s.stage = stage; }
static inline void confirm(State& s) { s.tries = 0; s.storageCrashes = 0; s.autoWiped = 0; s.lastCrash = 0; s.stage = ST_RUNNING; }   // l'avvio e' riuscito (qualche secondo di funzionamento regolare)

// ---- bip ----
// Riempie plan con la sequenza (durata in ms, 0 = silenzio da saltare...) come coppie {acceso, spento}. Restituisce il numero di coppie.
// Il motivo (1..5), poi una pausa lunga, poi il punto dell'avvio (1..9), poi una pausa finale.
struct Beep { uint16_t onMs; uint16_t offMs; };
static inline int beepPlan(int reason, int stage, Beep* plan, int maxN) {
  int n = 0;
  if (reason < 0) reason = 0;
  if (reason > 9) reason = 9;
  if (stage < 0) stage = 0;
  if (stage > 9) stage = 9;
  for (int i = 0; i < reason && n < maxN; ++i) plan[n++] = {120, (uint16_t)(i == reason - 1 ? 800 : 150)};
  for (int i = 0; i < stage && n < maxN; ++i) plan[n++] = {120, (uint16_t)(i == stage - 1 ? 1200 : 150)};
  return n;
}

}  // namespace pvboot

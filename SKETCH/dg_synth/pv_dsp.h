// pv_dsp.h - Motore audio stile Polivoks Mini (2 VCO + sub), monofonico oppure polifonico fino a 4 voci.
// Indipendente da Arduino / ESP-IDF: solo C++17 e <math.h>.
//
// Per voce:  VCO1 / VCO2 / SUB / NOISE -> mixer -> filtro (LP/BP 12 dB, saturato) -> VCA (envelope o gate)
// Condiviso: 1 LFO (pitch, cutoff, PWM), mixer, DC block e soft clip finali.
// Il volume NON e' piu' nel motore: l'uscita e' a livello pieno e i volumi OUT (I2S esterno) e SPK
// (altoparlante) si applicano nel task audio.
//
// Modo MONO: una sola voce, priorita' all'ultima nota, glide. Ogni nota premuta RITRIGGERA l'inviluppo,
//   anche se un'altra nota e' gia' tenuta (l'inviluppo riparte dal livello in cui si trova).
// Modo UNISON: come MONO (stesso trigger e glide) ma suonano TUTTE le voci disponibili sulla stessa nota,
//   con un leggero detune simmetrico e fase iniziale casuale: suono molto piu' grosso.
// Modo POLY: fino a PV_MAX_VOICES voci, la nota piu' vecchia viene rubata quando sono tutte occupate.
//
// Per risparmiare CPU i coefficienti che dipendono da pitch e cutoff (esponenziali, tangente) si
// ricalcolano ogni PV_CTRL_RATE campioni, non a ogni campione; solo il cross-mod VCO2->VCO1, che e'
// a frequenza audio, usa un exp2 approssimato velocissimo.
//
// Pensato per girare dal vivo senza disturbi: il codice del task audio (process e le funzioni che chiama) sta in RAM
// interna (IRAM) e non usa la libreria matematica (che sta in flash), cosi' l'attivita' del display, della cache e della
// PSRAM non lo rallenta; tutte le tabelle che legge sono copiate in RAM all'avvio; i parametri continui vengono smussati.
//
// Uso: Engine::init(48000); poi nel task audio Engine::process(buf, 64).
//      setParam()/noteOn()/noteOff() sono chiamabili da un altro task (lock-free).
#pragma once
#include <stdint.h>
#include <math.h>
#include <atomic>
#include "pv_params.h"

// IRAM sull'ESP32 (codice eseguito dalla RAM interna); sul PC non fa nulla. PV_INL: sempre "inline", cosi' le funzioni
// piccole finiscono dentro quelle in IRAM invece di restare in flash.
#if defined(ARDUINO_ARCH_ESP32) || defined(ESP_PLATFORM)
  #include "esp_attr.h"
  #define PV_IRAM IRAM_ATTR
#else
  #define PV_IRAM
#endif
#define PV_INL inline __attribute__((always_inline))

// 1 = filtro a frequenza di campionamento nativa, 2 = filtro girato due volte per campione
// (sovracampionamento grezzo, riduce l'aliasing della saturazione).
#ifndef PV_FILTER_OS
#define PV_FILTER_OS 2
#endif
// In modo POLY il filtro gira a frequenza nativa (1) anziche' due volte (2): meno CPU per voce.
#ifndef PV_POLY_FILTER_OS
#define PV_POLY_FILTER_OS 1
#endif
#ifndef PV_MAX_VOICES
#define PV_MAX_VOICES 8
#endif
// Detune massimo (in cent, +/-) delle voci estreme in UNISON
#ifndef PV_UNISON_CENTS
#define PV_UNISON_CENTS 8.f
#endif
#ifndef PV_CTRL_RATE
#define PV_CTRL_RATE 8
#endif
// Escursione del pitch bend in semitoni (+/-): 2 e' il valore standard dei sintetizzatori
#ifndef PV_BEND_RANGE
#define PV_BEND_RANGE 2.f
#endif

namespace pv {

static constexpr float PI_F = 3.14159265358979f;

PV_INL float fastTanh(float x) {
  if (x > 3.f) return 1.f;
  if (x < -3.f) return -1.f;
  float x2 = x * x;
  return x * (27.f + x2) / (27.f + 9.f * x2);
}

// 2^x senza chiamate di libreria: errore relativo < 2e-7 (0,0002 cent) per |x| < 100
PV_INL float fastExp2(float x) {
  if (x < -100.f) x = -100.f;
  if (x > 100.f) x = 100.f;
  int32_t fi = (int32_t)x;                       // parte intera per difetto, senza floorf
  if ((float)fi > x) --fi;
  const float f = x - (float)fi;
  const float p = 0.999999896f + f * (0.69315462f + f * (0.24014077f + f * (0.0558632827f + f * (0.00894621467f + f * 0.00189510729f))));
  union { float f; uint32_t u; } v;
  v.u = (uint32_t)(fi + 127) << 23;
  return v.f * p;
}

// exp(-x) per x >= 0
PV_INL float fastExpNeg(float x) { return fastExp2(-x * 1.4426950409f); }

// tan(x) per x in (0, 1.45): sin e cos con serie di Taylor, errore < 3e-7 relativo
PV_INL float fastTan(float x) {
  const float x2 = x * x;
  const float s = x * (1.f + x2 * (-0.16666667f + x2 * (0.0083333333f + x2 * (-0.00019841270f + x2 * (0.0000027557319f + x2 * (-0.000000025052108f))))));
  const float c = 1.f + x2 * (-0.5f + x2 * (0.041666667f + x2 * (-0.0013888889f + x2 * (0.000024801587f + x2 * (-0.00000027557319f)))));
  return s / c;
}

PV_INL float polyblep(float t, float dt) {
  if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
  if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
  return 0.f;
}

// wave: 0 triangolo (naive), 1 sega (PolyBLEP), 2 pulse (PolyBLEP). ph in [0,1), dt = f/fs
PV_INL float oscWave(int wave, float ph, float dt, float pw) {
  switch (wave) {
    case 0: return ph < 0.5f ? ph * 4.f - 1.f : 3.f - ph * 4.f;
    case 1: return 2.f * ph - 1.f - polyblep(ph, dt);
    default: {
      float v = ph < pw ? 1.f : -1.f;
      v += polyblep(ph, dt);
      float t2 = ph - pw;
      if (t2 < 0.f) t2 += 1.f;
      v -= polyblep(t2, dt);
      return v;
    }
  }
}

struct Lfo {
  float ph = 0.f;
  float sh = 0.f, shS = 0.f;               // S/H: valore casuale in corso e la sua versione con un raccordo di ~2 ms (niente scatti udibili)
  uint32_t rng = 0x2545F491u;
  // avanza di 'steps' campioni e restituisce il valore. wave: 0 triangolo, 1 S/H (sample and hold: a ogni periodo un nuovo valore casuale,
  // che resta fermo fino al periodo dopo), 2 rampa in salita, 3 rampa in discesa. Uscita -1..1
  PV_INL float advance(float rateHz, int wave, float fs, int steps) {
    ph += rateHz * (float)steps / fs;
    const bool wrapped = ph >= 1.f;
    ph -= (float)(int)ph;
    switch (wave) {
      case 0: return ph < 0.5f ? ph * 4.f - 1.f : 3.f - ph * 4.f;
      case 1: {
        if (wrapped) { rng = rng * 1664525u + 1013904223u; sh = (float)((rng >> 8) & 0xFFFF) * (2.f / 65535.f) - 1.f; }
        shS += (sh - shS) * (1.f - fastExpNeg((float)steps / (0.002f * fs)));
        return shS;
      }
      case 2: return 2.f * ph - 1.f;
      default: return 1.f - 2.f * ph;
    }
  }
};

// SVF ZDF/TPT a 12 dB/oct con saturazione sull'ingresso e sullo stato.
// k = 2 (nessuna risonanza) ... ~0.02 (quasi auto-oscillazione). Il carattere va tarato a orecchio.
// I coefficienti a1,a2,a3 si aggiornano con setCoef() a frequenza di controllo.
struct Svf {
  float ic1 = 0.f, ic2 = 0.f;
  float a1 = 1.f, a2 = 0.f, a3 = 0.f;
  PV_INL void setCoef(float g, float k) { a1 = 1.f / (1.f + g * (g + k)); a2 = g * a1; a3 = g * a2; }
  // bp: 0 = passa-basso, 1 = passa-banda; i valori intermedi mescolano le due uscite (la commutazione LP/BP e' una dissolvenza
  // di pochi ms, non uno scatto)
  PV_INL float run(float in, float k, float bp) {
    float v0 = fastTanh(in * 1.3f);
    float v3 = v0 - ic2;
    float v1 = a1 * ic1 + a2 * v3;
    float v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = fastTanh(2.f * v1 - ic1);
    ic2 = 2.f * v2 - ic2;
    return v2 + bp * (v1 * (0.5f + 0.5f * k) - v2);
  }
};

// Filtro a scala a 4 poli (24 dB/oct) nello stile del Minimoog. Ogni stadio e' un passa-basso TPT (nessun ritardo nell'anello), tra uno
// stadio e il successivo il segnale viene saturato come nei transistor della scala, e la risonanza (feedback dall'uscita all'ingresso) e'
// saturata a sua volta: il suono si schiaccia e "morde" alzando il livello o la risonanza, e con la risonanza al massimo il filtro
// auto-oscilla alla frequenza di taglio. Come nel Minimoog la risonanza si porta via i bassi.
// La frequenza e' quella dei poli: li' sta il picco di risonanza (il punto a -3 dB con risonanza zero e' piu' basso, circa 0,64 volte).
static const float LADDER_K = 4.2f;       // feedback al massimo della risonanza (4 = soglia di auto-oscillazione con stadi lineari)
static const float LADDER_DRIVE = 1.3f;   // spinta all'ingresso: quanto il filtro satura
static const float LADDER_GAIN = 1.1f;    // livello di uscita, tarato per avere circa lo stesso volume del filtro a 12 dB
static const float LADDER_COMP = 0.7f;    // compensazione del volume perso con la risonanza (0 = come il Minimoog vero, 1 = nessuna perdita dei bassi)
struct Ladder {
  float s1 = 0.f, s2 = 0.f, s3 = 0.f, s4 = 0.f;
  float G = 0.f, G2 = 0.f, G3 = 0.f, G4 = 0.f, iG = 1.f, k = 0.f, iDen = 1.f, comp = 1.f;
  PV_INL void clear() { s1 = s2 = s3 = s4 = 0.f; }
  // g = tan(pi * fc / fs); res 0..1
  PV_INL void setCoef(float g, float res, float compAmt = LADDER_COMP) {   // compAmt: quanto volume perso con la risonanza si recupera (dipende dal modello di synth)
    G = g / (1.f + g); G2 = G * G; G3 = G2 * G; G4 = G3 * G; iG = 1.f - G;
    k = LADDER_K * res; iDen = 1.f / (1.f + k * G4); comp = 1.f + compAmt * k;
  }
  PV_INL float run(float x) {
    x *= comp;                                                            // la risonanza si porta via i bassi: si recupera in parte il volume
    const float S = iG * (G3 * s1 + G2 * s2 + G * s3 + s4);               // parte dell'uscita che viene dagli stati
    const float yPred = (G4 * x + S) * iDen;                               // uscita prevista (stadi lineari): serve al feedback
    const float u = x - k * fastTanh(yPred);                               // feedback saturato
    float v = (u - s1) * G;                const float y1 = v + s1; s1 = y1 + v;
    v = (fastTanh(y1) - s2) * G;           const float y2 = v + s2; s2 = y2 + v;
    v = (fastTanh(y2) - s3) * G;           const float y3 = v + s3; s3 = y3 + v;
    v = (fastTanh(y3) - s4) * G;           const float y4 = v + s4; s4 = y4 + v;
    return y4;
  }
};

// Envelope: ADSR a segmenti esponenziali; in modalita' loop diventa un AD ciclico finche' il gate e' alto.
struct Env {
  enum Stage : uint8_t { ST_IDLE, ST_ATK, ST_DEC, ST_SUS, ST_REL };
  Stage st = ST_IDLE;
  float v = 0.f;
  void gateOn()  { st = ST_ATK; }
  void gateOff() { if (st != ST_IDLE) st = ST_REL; }
  PV_INL float process(float aC, float dC, float sus, float rC, bool loop) {
    switch (st) {
      case ST_ATK:
        v += (1.3f - v) * aC;
        if (v >= 1.f) { v = 1.f; st = ST_DEC; }
        break;
      case ST_DEC:
        if (loop) {
          v += (0.f - v) * dC;
          if (v <= 0.02f) st = ST_ATK;
        } else {
          v += (sus - v) * dC;
          if (fabsf(v - sus) < 0.001f) { v = sus; st = ST_SUS; }
        }
        break;
      case ST_SUS:
        if (loop) { st = ST_DEC; break; }
        v += (sus - v) * 0.01f;
        break;
      case ST_REL:
        v += (0.f - v) * rC;
        if (v < 0.0005f) { v = 0.f; st = ST_IDLE; }
        break;
      default: break;
    }
    return v;
  }
};

struct Voice {
  Env env;                                  // inviluppo del FILTRO
  Env envA;                                 // inviluppo dell'AMPLIFICATORE (stesso gate, tempi e livelli propri)
  Svf svf;
  Ladder lad;                               // filtro a scala (modo MOOG)
  float ph1 = 0.f, ph2 = 0.f, o2prev = 0.f, prevIn = 0.f, gateAmp = 0.f;
  float curNote = 60.f, targetNote = 60.f;
  float dt1 = 0.f, dt2 = 0.f;             // incrementi di fase base (senza cross-mod), aggiornati a frequenza di controllo
  float drift = 0.f, driftT = 0.f;          // modelli analogici (Prophet-5): deriva lenta dell'intonazione, in semitoni
  float tuneOfs = 0.f, cutOfs = 0.f;        // e piccola differenza fissa tra una voce e l'altra (intonazione in semitoni, cutoff in ottave)
  uint8_t subCnt = 0;
  uint8_t note = 0;
  bool gate = false;
  uint32_t age = 0;
  inline void gateOn()  { env.gateOn();  envA.gateOn(); }
  inline void gateOff() { env.gateOff(); envA.gateOff(); }
  inline bool active() const { return gate || envA.st != Env::ST_IDLE || gateAmp > 0.0005f; }   // la voce suona finche' l'inviluppo dell'AMP e' attivo
};

class Engine {
 public:
  enum Mode : uint8_t { MODE_MONO = 0, MODE_UNISON = 1, MODE_POLY = 2 };
  // Modello di synth (SETTINGS -> SYNTH MODEL): cambia il carattere del suono; il pannello lo cambia pv_ui.h. Non fa parte del preset.
  enum Model : uint8_t { MODEL_DG = 0, MODEL_P5 = 1, MODEL_N };

  void init(float sampleRate) {
    fs_ = sampleRate;
    for (int i = 0; i < P_COUNT; ++i) {
      norm_[i].store(PARAMS[i].defNorm, std::memory_order_relaxed);
      pd_[i] = PARAMS[i];                                           // copia in RAM interna (PARAMS sta in flash)
      span_[i] = (pd_[i].curve == C_EXP) ? log2f(pd_[i].maxV / pd_[i].minV) : 0.f;
    }
    uint32_t r = 0x9E3779B9u;                                       // generatore a parte: il rumore e le fasi del DG-SYNTH restano identici a prima
    auto r01 = [&r]() { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return (float)(r >> 8) * (1.f / 16777216.f); };
    for (int i = 0; i < PV_MAX_VOICES; ++i) {                       // ogni voce analogica e' un po' diversa dalle altre: fino a +-3 cent e +-4% di cutoff
      v_[i].tuneOfs = (r01() * 2.f - 1.f) * 0.03f;
      v_[i].cutOfs = (r01() * 2.f - 1.f) * 0.06f;
      v_[i].drift = v_[i].driftT = 0.f;
    }
    qh_.store(0); qt_.store(0);
    first_ = true;
  }

  // ---- API thread-safe (da MIDI / GUI / patch loader) ----
  void setParam(ParamId id, float norm) {
    if (norm < 0.f) norm = 0.f;
    if (norm > 1.f) norm = 1.f;
    norm_[id].store(norm, std::memory_order_relaxed);
  }
  float getParam(ParamId id) const { return norm_[id].load(std::memory_order_relaxed); }
  // true se nessuna voce suona (lettura approssimata da un altro task: basta per decidere quando salvare)
  bool idle() const {
    for (int i = 0; i < PV_MAX_VOICES; ++i) if (v_[i].active()) return false;
    return true;
  }
  void noteOn(uint8_t note, uint8_t vel)  { push({EV_ON, note, vel}); }
  void noteOff(uint8_t note)              { push({EV_OFF, note, 0}); }
  void allNotesOff()                      { push({EV_ALL_OFF, 0, 0}); }
  // pitch bend in semitoni (positivo = su); l'escursione standard e' PV_BEND_RANGE. Vale per tutte le voci e si smussa in ~3 ms.
  void setPitchBend(float semitones)      { bend_.store(semitones, std::memory_order_relaxed); }
  // volume generale da MIDI (CC7, il cursore del volume della tastiera): moltiplica le due uscite (OUT e SPK) senza toccarne le
  // manopole. 1 = pieno (e' il valore all'accensione, finche' non arriva un CC7).
  void setMasterVolume(float g)           { master_.store(g < 0.f ? 0.f : (g > 1.f ? 1.f : g), std::memory_order_relaxed); }
  float masterVolume() const              { return master_.load(std::memory_order_relaxed); }
  // limite di voci usate in POLY e UNISON (2..PV_MAX_VOICES): il task di controllo lo abbassa se la CPU e' al limite
  void setMaxVoices(int n) { if (n < 2) n = 2; if (n > PV_MAX_VOICES) n = PV_MAX_VOICES; maxVoices_.store((uint8_t)n); }
  int maxVoices() const { return maxVoices_.load(); }
  // quante voci sono state elaborate nell'ultimo blocco (serve a stimare il costo per voce)
  int activeVoices() const { return activeNow_.load(std::memory_order_relaxed); }
  void setModel(int m) { model_.store((uint8_t)(m >= 0 && m < MODEL_N ? m : 0), std::memory_order_relaxed); }
  int model() const { return model_.load(std::memory_order_relaxed); }

  // ---- Chiamare SOLO dal task audio ----
  PV_IRAM void process(float* out, int n) {
    float p[P_COUNT];
    for (int i = 0; i < P_SEQ_TEMPO; ++i)                    // anche quelli degli effetti (non usati qui): costa pochissimo
      p[i] = mapFast(i, norm_[i].load(std::memory_order_relaxed));
    for (int i = P_SEQ_TEMPO; i < P_SYNC; ++i) p[i] = 0.f;   // il sequencer ha i suoi parametri e li legge fuori dal motore (pv_seq.h)
    for (int i = P_SYNC; i < P_COUNT; ++i)                   // quelli aggiunti dopo il sequencer (pannelli dei synth anni '80)
      p[i] = mapFast(i, norm_[i].load(std::memory_order_relaxed));
    const int model = model_.load(std::memory_order_relaxed);
    const bool p5 = model == MODEL_P5;
    p5Glide_ = p5 && norm_[P_GLIDE].load(std::memory_order_relaxed) >= 0.01f;

    const int modeNow = (int)p[P_POLY];
    if (modeNow != mode_) {                        // cambio di modo: rilascia tutto (prima di leggere le note in coda)
      mode_ = modeNow;
      stackN_ = 0;
      for (int i = 0; i < PV_MAX_VOICES; ++i) { v_[i].gate = false; v_[i].gateOff(); }
    }
    drainEvents();
    const bool poly = (mode_ == MODE_POLY);
    const bool unison = (mode_ == MODE_UNISON);
    const int cap = maxVoices_.load();
    nGate_ = unison ? cap : 1;                     // voci che seguono il gate in MONO / UNISON
    if (!poly) updateGateMono(false);

    { int na = 0; for (int i = 0; i < PV_MAX_VOICES; ++i) if (v_[i].active()) ++na; activeNow_.store((uint8_t)na, std::memory_order_relaxed); }

    const int r1 = (int)p[P_OSC1_RANGE] - 2;      // 8' = 0, 4' = +1 ottava
    const int r2 = (int)p[P_OSC2_RANGE] - 2;
    const int w1 = (int)p[P_OSC1_WAVE];
    const int w2 = (int)p[P_OSC2_WAVE];
    const int lfoWave = (int)p[P_LFO_WAVE];
    // PROPHET-5: niente sub-oscillatore, filtro sempre a 24 dB, amplificatore sempre comandato dal suo inviluppo, niente tremolo. I parametri che il suo
    // pannello non ha si ignorano (restano nel preset: tornando al DG-SYNTH suonano come prima)
    const int subMode = p5 ? 0 : (int)p[P_SUB];
    // Il filtro e' il MOOG a scala (24 dB/oct). L'unica eccezione e' il passa-banda (valore 2 del parametro), che non si puo' scegliere dal
    // pannello ma resta per i preset che lo usavano; i valori 0 (il vecchio LP 12 dB) e 1 suonano entrambi come MOOG.
    const int fmode = p5 ? 0 : (int)p[P_FILT_MODE];
    const float bpT = fmode == 2 ? 1.f : 0.f;
    const float moogT = fmode == 2 ? 0.f : 1.f;
    const float ampEnvT = p5 ? 1.f : p[P_AMP_ENV];  // quanto l'inviluppo AMP comanda l'ampiezza (0 = solo gate)
    const float ampLfoT = p5 ? 0.f : p[P_AMP_LFO];  // profondita' del tremolo
    const bool syncOn = p[P_SYNC] > 0.5f;           // OSC SYNC: il VCO1 riparte a ogni giro del VCO2
    const float pmFenvT = p[P_PM_FENV];             // POLY-MOD: semitoni del VCO1 con l'inviluppo del filtro al massimo
    // carattere del filtro: il Prophet-5 (CEM3320) e' piu' pulito del DG-SYNTH (meno spinta in ingresso) e perde un po' piu' di bassi con la risonanza
    const float ladDrive = p5 ? 0.8f : LADDER_DRIVE, ladGain = p5 ? LADDER_GAIN * LADDER_DRIVE / 0.8f : LADDER_GAIN, ladComp = p5 ? 0.45f : LADDER_COMP;

    const float nGlide = norm_[P_GLIDE].load(std::memory_order_relaxed);
    const float glideT = (nGlide < 0.01f || (poly && !p5)) ? 0.f : p[P_GLIDE];    // il glide vale in MONO e UNISON (nel PROPHET-5 anche in POLY, come sull'originale)
    const int CR = PV_CTRL_RATE;
    const float glideCc = glideT <= 0.f ? 1.f : 1.f - fastExpNeg(3.f * (float)CR / (glideT * fs_));

    // ---- PROPHET-5: i tasti del suo pannello (con il DG-SYNTH questi valori lasciano il suono esattamente com'era) ----
    const bool aSaw = p[P_A_SAW] > 0.5f, aSqr = p[P_A_SQR] > 0.5f, bSaw = p[P_B_SAW] > 0.5f, bTri = p[P_B_TRI] > 0.5f, bSqr = p[P_B_SQR] > 0.5f;
    const bool bLo = p5 && p[P_B_LOFREQ] > 0.5f, bKbd = !p5 || p[P_B_KBD] > 0.5f;
    const bool pmFA = !p5 || p[P_PM_FREQA] > 0.5f;          // DG-SYNTH: la poly-mod (cross-mod) va sempre alla frequenza del VCO1
    const bool pmPWA = p5 && p[P_PM_PWA] > 0.5f, pmFil = p5 && p[P_PM_FILT] > 0.5f;
    const bool lSaw = p[P_LFO_SAW] > 0.5f, lTri = p[P_LFO_TRI] > 0.5f, lSqr = p[P_LFO_SQR] > 0.5f;
    const bool wFA = p5 && p[P_WM_FREQA] > 0.5f, wFB = p5 && p[P_WM_FREQB] > 0.5f, wPA = p5 && p[P_WM_PWA] > 0.5f, wPB = p5 && p[P_WM_PWB] > 0.5f, wFil = p5 && p[P_WM_FILT] > 0.5f;
    const bool relOn = !p5 || p[P_REL_ON] > 0.5f;           // RELEASE spento: la nota si chiude subito al rilascio
    const float vint = p5 ? p[P_VINTAGE] * 2.f : 0.f;       // VINTAGE: 0.5 = la deriva di partenza
    const float pwBT = p[P_PW_B], wmMixT = p[P_WM_MIX];
    const float wheelT = p5 ? p[P_LFO_AMT] + norm_[P_LFO_PITCH].load(std::memory_order_relaxed) : 0.f;   // INITIAL AMOUNT + rotella di modulazione (CC1)

    const float aC = coefFor(p[P_ATTACK], 1.466f);   // bersaglio 1.3 -> raggiunge 1.0 in 'attack'
    const float dC = coefFor(p[P_DECAY], 4.6f);
    const float rC = relOn ? coefFor(p[P_RELEASE], 4.6f) : coefFor(0.004f, 4.6f);
    const float sus = p[P_SUSTAIN];
    const float aCa = coefFor(p[P_AENV_ATTACK], 1.466f);   // inviluppo AMP
    const float dCa = coefFor(p[P_AENV_DECAY], 4.6f);
    const float rCa = relOn ? coefFor(p[P_AENV_RELEASE], 4.6f) : coefFor(0.004f, 4.6f);
    const float susA = p[P_AENV_SUSTAIN];

    const float tune2T = p[P_OSC2_TUNE];
    const float masterT = p[P_MASTER_TUNE] * 0.01f;   // cent -> semitoni
    const float lfoPitchT = p[P_LFO_PITCH];
    const float crossT = p[P_CROSSMOD];               // 0..1 = 0..12 semitoni di deviazione, quindi 2^(o2 * crossMod) sul pitch
    const float filtEnvT = p[P_FILT_ENV];
    const float filtLfoT = p[P_FILT_LFO];
    const float kbdT = p[P_KBD_TRK];                // keyboard tracking: 0..1 = 0..100% (un'ottava di cutoff per ogni ottava di tastiera)
    const float lfoRate = p[P_LFO_RATE];

    const float cutT = p[P_CUTOFF];
    const float kT = 2.f - 1.98f * p[P_RES];
    const float pwT = p[P_PW];
    const float pwmT = p[P_PWM_DEPTH];
    const float m1T = p[P_MIX_OSC1], m2T = p[P_MIX_OSC2], msT = p[P_MIX_SUB], mnT = p[P_MIX_NOISE];

    // detune delle voci in UNISON: distribuito in modo uniforme tra -spread e +spread (in semitoni)
    float detune[PV_MAX_VOICES];
    for (int i = 0; i < PV_MAX_VOICES; ++i) detune[i] = 0.f;
    if (unison && cap > 1) {
      const float spreadSemi = PV_UNISON_CENTS * 0.01f;
      for (int i = 0; i < cap; ++i) detune[i] = ((2.f * (float)i / (float)(cap - 1)) - 1.f) * spreadSemi;
    }

    const float bendT = bend_.load(std::memory_order_relaxed);
    if (first_) {
      cutS_ = cutT; kS_ = kT; pwS_ = pwT; pwmS_ = pwmT;
      m1S_ = m1T; m2S_ = m2T; msS_ = msT; mnS_ = mnT;
      bpS_ = bpT; moogS_ = moogT; ampEnvS_ = ampEnvT; ampLfoS_ = ampLfoT; bendS_ = bendT;
      tune2S_ = tune2T; masterS_ = masterT; lfoPitchS_ = lfoPitchT; crossS_ = crossT; filtEnvS_ = filtEnvT; filtLfoS_ = filtLfoT; kbdS_ = kbdT; pmFenvS_ = pmFenvT;
      pwBS_ = pwBT; wmixS_ = wmMixT; wamtS_ = wheelT;
      for (int i = 0; i < PV_MAX_VOICES; ++i) v_[i].curNote = v_[i].targetNote;
      first_ = false;
    }

    const float smCc = 1.f - fastExpNeg((float)CR / (0.01f * fs_));      // ~10 ms, per passo di controllo
    const float smFast = 1.f - fastExpNeg((float)CR / (0.003f * fs_));   // ~3 ms: commutazioni e pitch bend
    const float gateC = 1.f - fastExpNeg(1.f / (0.002f * fs_));          // ~2 ms
    const bool os2 = !poly && !unison ? true : (PV_POLY_FILTER_OS == 2);
    const float fsOs = fs_ * ((PV_FILTER_OS == 2 && os2) ? 2.f : 1.f);
    const float cutMax = 0.42f * fsOs < 18000.f ? 0.42f * fsOs : 18000.f;
    static const float INV_SQRT[9] = {1.f, 1.f, 0.70710678f, 0.57735027f, 0.5f, 0.44721360f, 0.40824829f, 0.37796447f, 0.35355339f};
    const float voiceGain = poly ? 0.7f : (unison ? 1.3f * INV_SQRT[cap > 8 ? 8 : (cap < 1 ? 1 : cap)] : 1.f);
    const float invFs = 1.f / fs_;

    for (int i0 = 0; i0 < n; i0 += CR) {
      const int cnt = (n - i0 < CR) ? (n - i0) : CR;

      // ---- passo di controllo: parametri smussati, LFO, coefficienti di ogni voce ----
      cutS_ += (cutT - cutS_) * smCc;  kS_ += (kT - kS_) * smCc;
      pwS_ += (pwT - pwS_) * smCc;     pwmS_ += (pwmT - pwmS_) * smCc;
      m1S_ += (m1T - m1S_) * smCc;     m2S_ += (m2T - m2S_) * smCc;
      msS_ += (msT - msS_) * smCc;     mnS_ += (mnT - mnS_) * smCc;
      tune2S_ += (tune2T - tune2S_) * smCc;      masterS_ += (masterT - masterS_) * smCc;      // anche questi senza gradini:
      lfoPitchS_ += (lfoPitchT - lfoPitchS_) * smCc;  filtEnvS_ += (filtEnvT - filtEnvS_) * smCc;   // girare l'encoder mentre si suona
      filtLfoS_ += (filtLfoT - filtLfoS_) * smCc;     crossS_ += (crossT - crossS_) * smCc;          // non deve fare scalini
      kbdS_ += (kbdT - kbdS_) * smCc;
      pmFenvS_ += (pmFenvT - pmFenvS_) * smCc;
      if (pmFenvT == 0.f && pmFenvS_ < 1e-4f) pmFenvS_ = 0.f;
      if (crossT == 0.f && crossS_ < 1e-4f) crossS_ = 0.f;                                         // a zero si risparmia l'exp2 per campione
      const float tune2 = tune2S_, master = masterS_, lfoPitch = lfoPitchS_, crossMod = crossS_, filtEnv = filtEnvS_, filtLfo = filtLfoS_;
      bpS_ += (bpT - bpS_) * smFast;  moogS_ += (moogT - moogS_) * smFast;  bendS_ += (bendT - bendS_) * smFast;
      // filtro: a 12 dB (LP/BP) e/o a scala (MOOG), con una dissolvenza di pochi ms quando si cambia modo; quello che non serve non si calcola
      const bool useL = moogS_ > 0.001f, useS = moogS_ < 0.999f;
      auto filt = [&](Voice& vv, float x) -> float {
        float ys = 0.f, yl = 0.f;
        if (useS) ys = vv.svf.run(x, kS_, bpS_);
        if (useL) yl = vv.lad.run(x * ladDrive) * ladGain;
        return ys + moogS_ * (yl - ys);
      };
      ampEnvS_ += (ampEnvT - ampEnvS_) * smCc;  ampLfoS_ += (ampLfoT - ampLfoS_) * smCc;      // anche le quantita' AMP senza gradini
      const float lfo = lfo_.advance(lfoRate, lfoWave, fs_, cnt);

      const float trem = 1.f - ampLfoS_ * 0.5f * (1.f - lfo);       // tremolo: l'LFO (-1..1) porta l'ampiezza tra 1 e 1 - profondita'
      float pw = 0.05f + 0.9f * pwS_ + 0.45f * pwmS_ * lfo;         // PWM: l'LFO muove la larghezza
      // PROPHET-5: WHEEL-MOD = LFO (le forme accese, sommate) e rumore mescolati da SOURCE MIX, per INITIAL AMOUNT + rotella, verso i tasti DESTINATION
      float wmod = 0.f, wamt = 0.f, pwB = 0.5f;
      if (p5) {
        const float ph = lfo_.ph;
        float l = 0.f; int nsh = 0;
        if (lSaw) { l += 2.f * ph - 1.f; ++nsh; }
        if (lTri) { l += ph < 0.5f ? ph * 4.f - 1.f : 3.f - ph * 4.f; ++nsh; }
        if (lSqr) { l += ph < 0.5f ? 1.f : -1.f; ++nsh; }
        if (nsh > 1) l *= 1.f / (float)nsh;
        wnS_ += (noise() - wnS_) * 0.25f;                           // rumore appena smussato
        wmixS_ += (wmMixT - wmixS_) * smCc;  wamtS_ += (wheelT - wamtS_) * smCc;  pwBS_ += (pwBT - pwBS_) * smCc;
        wamt = wamtS_ > 1.f ? 1.f : wamtS_;
        wmod = (l * (1.f - wmixS_) + 2.f * wnS_ * wmixS_) * wamt;
        pw = 0.05f + 0.9f * pwS_ + (wPA ? 0.45f * wmod : 0.f);
        pwB = 0.05f + 0.9f * pwBS_ + (wPB ? 0.45f * wmod : 0.f);
        if (pwB < 0.05f) pwB = 0.05f;
        if (pwB > 0.95f) pwB = 0.95f;
      }
      if (pw < 0.05f) pw = 0.05f;
      if (pw > 0.95f) pw = 0.95f;

      float acc[PV_CTRL_RATE];
      for (int j = 0; j < cnt; ++j) acc[j] = 0.f;

      for (int vi = 0; vi < PV_MAX_VOICES; ++vi) {
        Voice& v = v_[vi];
        if (!v.active()) continue;
        if (unison) v.targetNote = v_[0].targetNote;                // tutte le voci inseguono la stessa nota

        v.curNote += (v.targetNote - v.curNote) * glideCc;
        float base = v.curNote + master + (p5 ? 0.f : lfo * lfoPitch) + bendS_ + detune[vi];   // (nel PROPHET-5 la rotella va al WHEEL-MOD)
        float ana = 0.f;
        if (p5) {                                                // oscillatori analogici: ogni voce e' un po' stonata e si muove piano (fino a +-6 cent con VINTAGE a meta')
          if ((rnd() & 1023u) == 0u) v.driftT = (rand01() * 2.f - 1.f) * 0.06f;
          v.drift += (v.driftT - v.drift) * 0.0015f;
          ana = (v.tuneOfs + v.drift) * vint;
          base += ana;
        }
        float semi1 = base + 12.f * (float)r1;
        if (pmFenvS_ > 0.f && pmFA) semi1 += pmFenvS_ * v.env.v; // POLY-MOD: l'inviluppo del filtro alza il VCO1
        float semi2 = base + tune2 + 12.f * (float)r2;
        if (p5) {
          const float wSemi = wmod * wamt * 12.f;                // WHEEL-MOD sulla frequenza: fino a un'ottava
          if (wFA) semi1 += wSemi;
          if (!bKbd) semi2 = 60.f + master + bendS_ + detune[vi] + ana + tune2 + 12.f * (float)r2;   // KEYBOARD spento: l'oscillatore B non segue i tasti
          if (bLo) semi2 -= 84.f;                                // LO FREQ: sette ottave sotto (diventa una modulazione lenta)
          if (wFB) semi2 += wSemi;
        }
        v.dt1 = 440.f * fastExp2((semi1 - 69.f) * (1.f / 12.f)) * invFs;
        v.dt2 = 440.f * fastExp2((semi2 - 69.f) * (1.f / 12.f)) * invFs;
        if (v.dt1 > 0.45f) v.dt1 = 0.45f;
        if (v.dt2 > 0.45f) v.dt2 = 0.45f;

        // keyboard tracking: il cutoff segue la nota della voce (con il glide), rispetto al Do4 (MIDI 60); a zero non cambia nulla
        float cutOct;
        if (!p5) cutOct = filtEnv * v.env.v + filtLfo * lfo + kbdS_ * (v.curNote - 60.f) * (1.f / 12.f);
        else {                                                   // PROPHET-5: niente FILTER LFO del DG-SYNTH; WHEEL-MOD e POLY-MOD sul filtro se accesi
          cutOct = filtEnv * v.env.v + kbdS_ * (v.curNote - 60.f) * (1.f / 12.f) + v.cutOfs * vint;
          if (wFil) cutOct += wmod * 3.f;
          if (pmFil) cutOct += pmFenvS_ * (1.f / 12.f) * v.env.v + crossMod * 3.f * v.o2prev;
        }
        float cutHz = cutS_ * fastExp2(cutOct);
        if (cutHz < 20.f) cutHz = 20.f;
        if (cutHz > cutMax) cutHz = cutMax;
        const float gF = fastTan(PI_F * cutHz / fsOs);
        v.svf.setCoef(gF, kS_);
        if (useL) { float resL = (2.f - kS_) * (1.f / 1.98f); if (resL < 0.f) resL = 0.f; if (resL > 1.f) resL = 1.f; v.lad.setCoef(gF, resL, ladComp); }
        else v.lad.clear();                                      // fermo: parte da zero quando si accende
        if (!useS) { v.svf.ic1 = 0.f; v.svf.ic2 = 0.f; }

        // ---- campioni della voce ----
        for (int j = 0; j < cnt; ++j) {
          v.env.process(aC, dC, sus, rC, false);                  // inviluppo del filtro: il valore lo legge il cutoff a ogni passo di controllo
          const float e = v.envA.process(aCa, dCa, susA, rCa, false);   // inviluppo dell'AMP

          float dt1 = v.dt1;
          if (crossMod > 0.f && pmFA) {                          // cross-mod a frequenza audio
            dt1 *= fastExp2(v.o2prev * crossMod);
            if (dt1 > 0.45f) dt1 = 0.45f;
          }
          const float dt2 = v.dt2;

          v.ph2 += dt2;
          bool synced = false;
          if (v.ph2 >= 1.f) {
            v.ph2 -= 1.f;
            if (syncOn) { v.ph1 = v.ph2 * dt1 / dt2; synced = true; }   // hard sync: il VCO1 riparte insieme al VCO2 (dalla frazione di campione gia' passata)
          }
          if (!synced) {
            v.ph1 += dt1;
            if (v.ph1 >= 1.f) { v.ph1 -= 1.f; v.subCnt = (uint8_t)((v.subCnt + 1) & 3); }
          }

          float s1, s2;
          if (!p5) {
            s1 = oscWave(w1, v.ph1, dt1, pw);
            s2 = oscWave(w2, v.ph2, dt2, pw);
          } else {                                               // PROPHET-5: le forme accese si sommano; POLY-MOD puo' muovere la larghezza dell'impulso A
            float pwA = pw;
            if (pmPWA) { pwA += 0.45f * (pmFenvS_ * (1.f / 48.f) * v.env.v + crossMod * v.o2prev); if (pwA < 0.05f) pwA = 0.05f; if (pwA > 0.95f) pwA = 0.95f; }
            s1 = (aSaw ? oscWave(1, v.ph1, dt1, pwA) : 0.f) + (aSqr ? oscWave(2, v.ph1, dt1, pwA) : 0.f);
            s2 = (bSaw ? oscWave(1, v.ph2, dt2, pwB) : 0.f) + (bTri ? oscWave(0, v.ph2, dt2, pwB) : 0.f) + (bSqr ? oscWave(2, v.ph2, dt2, pwB) : 0.f);
          }
          v.o2prev = s2;

          float sub = 0.f;
          if (subMode > 0) {                                     // sub agganciato in fase al VCO1
            const float invN = (subMode == 1) ? 0.5f : 0.25f;
            const float cnt2 = (float)((subMode == 1) ? (v.subCnt & 1) : v.subCnt);
            sub = oscWave(2, (cnt2 + v.ph1) * invN, dt1 * invN, subMode == 3 ? 0.25f : 0.5f);
          }

          const float mix = (s1 * m1S_ + s2 * m2S_ + sub * msS_ + noise() * mnS_) * 0.6f;

#if PV_FILTER_OS == 2
          float y;
          if (os2) {
            y = 0.5f * (filt(v, 0.5f * (v.prevIn + mix)) + filt(v, mix));
            v.prevIn = mix;
          } else {
            y = filt(v, mix);
          }
#else
          float y = filt(v, mix);
#endif
          v.gateAmp += ((v.gate ? 1.f : 0.f) - v.gateAmp) * gateC;
          const float amp = (e + (1.f - ampEnvS_) * (v.gateAmp - e)) * trem;   // AMP ENV: 0 = solo gate, 1 = inviluppo completo
          acc[j] += y * amp * voiceGain;
        }
      }

      for (int j = 0; j < cnt; ++j) {
        const float y = acc[j];
        const float dc = y - dcX_ + 0.9995f * dcY_;              // DC blocker (~4 Hz)
        dcX_ = y; dcY_ = dc;
        out[i0 + j] = fastTanh(dc);
      }
    }
  }

 private:
  enum EvType : uint8_t { EV_ON, EV_OFF, EV_ALL_OFF };
  struct Ev { uint8_t type, a, b; };

  void push(const Ev& e) {
    uint8_t h = qh_.load(std::memory_order_relaxed);
    uint8_t nx = (uint8_t)((h + 1) & 63);
    if (nx == qt_.load(std::memory_order_acquire)) return;   // coda piena: scarta
    q_[h] = e;
    qh_.store(nx, std::memory_order_release);
  }
  PV_IRAM void drainEvents() {
    uint8_t t = qt_.load(std::memory_order_relaxed);
    while (t != qh_.load(std::memory_order_acquire)) {
      if (mode_ == MODE_POLY) handlePoly(q_[t]); else handleMono(q_[t]);
      t = (uint8_t)((t + 1) & 63);
    }
    qt_.store(t, std::memory_order_release);
  }

  // ---- MONO e UNISON: ultima nota, trigger a ogni pressione; in UNISON suonano nGate_ voci insieme ----
  PV_IRAM void handleMono(const Ev& e) {
    switch (e.type) {
      case EV_ON:
        removeNote(e.a);
        if (stackN_ < MAXN) stack_[stackN_++] = e.a;
        v_[0].targetNote = (float)e.a;
        break;
      case EV_OFF:
        removeNote(e.a);
        if (stackN_ > 0) v_[0].targetNote = (float)stack_[stackN_ - 1];   // ultima nota ancora premuta
        break;
      default:
        stackN_ = 0;
        break;
    }
    updateGateMono(e.type == EV_ON);   // ogni pressione ritriggera l'inviluppo; il gate cade solo quando non resta nessuna nota
  }
  PV_IRAM void removeNote(uint8_t note) {
    int j = 0;
    for (int i = 0; i < stackN_; ++i) if (stack_[i] != note) stack_[j++] = stack_[i];
    stackN_ = j;
  }
  PV_IRAM void updateGateMono(bool retrigger) {
    const bool g = stackN_ > 0;
    for (int i = 0; i < PV_MAX_VOICES; ++i) {
      Voice& v = v_[i];
      const bool want = g && i < nGate_;
      if (want && !v.gate) {
        if (mode_ == MODE_UNISON && !v.active()) {                   // voce di unison che parte da ferma: fase casuale
          v.ph1 = rand01(); v.ph2 = rand01(); v.subCnt = 0;
          v.svf.ic1 = v.svf.ic2 = 0.f; v.prevIn = 0.f;
          v.curNote = v_[0].targetNote;
        }
        v.gateOn();
      } else if (want && retrigger) {
        v.gateOn();                                                  // nota nuova con un tasto gia' tenuto: i due inviluppi ripartono
      } else if (!want && v.gate) {
        v.gateOff();
      }
      v.gate = want;
    }
  }

  // ---- POLY: assegnazione delle voci ----
  PV_IRAM int allocVoice(uint8_t note) {
    const int cap = maxVoices_.load();
    for (int i = 0; i < cap; ++i) if (v_[i].gate && v_[i].note == note) return i;    // stessa nota: ritrigger
    for (int i = 0; i < cap; ++i) if (!v_[i].active()) return i;                      // voce libera
    int best = -1;                                                                     // altrimenti: ruba la piu' in rilascio e piu' bassa
    float bestV = 2.f;
    for (int i = 0; i < cap; ++i)
      if (!v_[i].gate && v_[i].envA.v < bestV) { bestV = v_[i].envA.v; best = i; }
    if (best >= 0) return best;
    best = 0;                                                                          // tutte tenute: la piu' vecchia
    for (int i = 1; i < cap; ++i) if (v_[i].age < v_[best].age) best = i;
    return best;
  }
  PV_IRAM void handlePoly(const Ev& e) {
    switch (e.type) {
      case EV_ON: {
        Voice& v = v_[allocVoice(e.a)];
        if (!v.active()) { v.svf.ic1 = v.svf.ic2 = 0.f; v.prevIn = 0.f; v.ph1 = v.ph2 = 0.f; v.gateAmp = 0.f; }   // voce nuova: stato pulito
        v.note = e.a;
        v.targetNote = (float)e.a;
        if (!p5Glide_) v.curNote = (float)e.a;                   // PROPHET-5 con GLIDE: la voce scivola dalla sua nota di prima
        v.gate = true;
        v.gateOn();
        v.age = ++age_;
        break;
      }
      case EV_OFF:
        for (int i = 0; i < PV_MAX_VOICES; ++i)
          if (v_[i].gate && v_[i].note == e.a) { v_[i].gate = false; v_[i].gateOff(); }
        break;
      default:
        for (int i = 0; i < PV_MAX_VOICES; ++i) { v_[i].gate = false; v_[i].gateOff(); }
        break;
    }
  }

  PV_IRAM float coefFor(float timeS, float div) const {
    float tau = timeS / div;
    return 1.f - fastExpNeg(1.f / (tau * fs_));
  }

  // come mapParam() ma con la tabella copiata in RAM interna e senza libreria matematica
  PV_IRAM float mapFast(int i, float n) const {
    const ParamDef& d = pd_[i];
    switch (d.curve) {
      case C_STEP: return (float)(int)(n * (float)(d.steps - 1) + 0.5f);
      case C_EXP:  return d.minV * fastExp2(n * span_[i]);
      case C_QUAD: return d.minV + (d.maxV - d.minV) * n * n;
      default: {
        if (d.detent) {
          const float w = 0.03f;
          const float c = n - 0.5f;
          if (fabsf(c) < w) n = 0.5f;
          else n = 0.5f + (c > 0.f ? (c - w) : (c + w)) * 0.5f / (0.5f - w);
        }
        return d.minV + (d.maxV - d.minV) * n;
      }
    }
  }
  PV_INL uint32_t rnd() { rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5; return rng_; }
  PV_INL float noise() { return (float)(int32_t)rnd() * (1.f / 2147483648.f); }
  PV_INL float rand01() { return (float)(rnd() >> 8) * (1.f / 16777216.f); }

  static constexpr int MAXN = 16;

  float fs_ = 48000.f;
  std::atomic<float> norm_[P_COUNT];
  ParamDef pd_[P_COUNT];                    // copia dei parametri in RAM interna
  float span_[P_COUNT];                     // log2(max/min) dei parametri esponenziali
  Ev q_[64];
  std::atomic<uint8_t> qh_{0}, qt_{0};
  std::atomic<uint8_t> maxVoices_{PV_MAX_VOICES};
  std::atomic<uint8_t> activeNow_{0};

  Voice v_[PV_MAX_VOICES];
  uint32_t age_ = 0;
  int mode_ = MODE_MONO;
  int nGate_ = 1;
  uint8_t stack_[MAXN];
  int stackN_ = 0;

  Lfo lfo_;
  float dcX_ = 0.f, dcY_ = 0.f;
  uint32_t rng_ = 22222u;
  bool first_ = true;
  float cutS_ = 2000.f, kS_ = 1.6f, pwS_ = 0.5f, pwmS_ = 0.f;
  float m1S_ = 0.f, m2S_ = 0.f, msS_ = 0.f, mnS_ = 0.f;
  float bpS_ = 0.f, moogS_ = 0.f, ampEnvS_ = 1.f, ampLfoS_ = 0.f, bendS_ = 0.f;
  std::atomic<float> bend_{0.f};            // pitch bend in semitoni (scritto dal task MIDI)
  std::atomic<float> master_{1.f};          // volume generale MIDI (CC7)
  float kbdS_ = 0.f;
  float tune2S_ = 0.f, masterS_ = 0.f, lfoPitchS_ = 0.f, crossS_ = 0.f, filtEnvS_ = 0.f, filtLfoS_ = 0.f;
  float pmFenvS_ = 0.f;
  float pwBS_ = 0.5f, wnS_ = 0.f, wmixS_ = 0.f, wamtS_ = 0.f;   // PROPHET-5: larghezza B, rumore e quantita' del WHEEL-MOD
  bool p5Glide_ = false;                    // PROPHET-5 con GLIDE: anche in POLY ogni voce scivola dalla sua nota di prima
  std::atomic<uint8_t> model_{MODEL_DG};
};

}  // namespace pv

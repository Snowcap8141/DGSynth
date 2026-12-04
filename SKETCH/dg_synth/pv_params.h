// pv_params.h - Tabella parametri unica del synth stile Polivoks Mini (2 VCO)
// Indipendente da Arduino / ESP-IDF.
// Da questa tabella derivano: DSP, GUI (LVGL), mappatura MIDI CC e salvataggio patch.
// Ogni parametro e' memorizzato NORMALIZZATO (0..1); mapParam() lo converte nel valore fisico.
// Range e curve sono scelte di progetto: si ritoccano qui, a orecchio.
#pragma once
#include <stdint.h>
#include <math.h>

namespace pv {

enum ParamId : uint8_t {
  P_OSC1_RANGE, P_OSC1_WAVE, P_OSC2_RANGE, P_OSC2_WAVE,
  P_OSC2_TUNE, P_MASTER_TUNE,
  P_PW, P_PWM_DEPTH, P_SUB, P_GLIDE, P_LFO_PITCH, P_CROSSMOD,
  P_LFO_WAVE, P_LFO_RATE,
  P_CUTOFF, P_RES, P_FILT_MODE, P_FILT_ENV, P_FILT_LFO,
  P_ATTACK, P_DECAY, P_SUSTAIN, P_RELEASE, P_ENV_MODE,
  P_AMP_MODE, P_GATE_ON,
  P_MIX_OSC1, P_MIX_OSC2, P_MIX_SUB, P_MIX_NOISE, P_VOLUME,
  P_SPK_VOLUME, P_POLY,   // aggiunti dopo: tenere in fondo, cosi' i preset vecchi restano validi
  // ---- effetti (dopo il motore): riverbero, eco, flanger, chorus ----
  P_REV_ON, P_REV_SIZE, P_REV_DAMP, P_REV_MIX,
  P_ECHO_ON, P_ECHO_TIME, P_ECHO_FB, P_ECHO_TONE, P_ECHO_MIX, P_ECHO_PING,
  P_FLG_ON, P_FLG_RATE, P_FLG_DEPTH, P_FLG_FB, P_FLG_MIX,
  P_CHO_ON, P_CHO_RATE, P_CHO_DEPTH, P_CHO_MIX,
  // ---- secondo inviluppo, dedicato all'amplificatore (aggiunti in fondo: preset e CC MIDI esistenti restano validi) ----
  // L'inviluppo "filtro" resta P_ATTACK..P_RELEASE + P_FILT_ENV; quello dell'AMP e' P_AENV_*, e P_AMP_ENV / P_AMP_LFO sono le
  // quantita' di inviluppo e di LFO sull'ampiezza (sezione AMP MOD).
  P_AENV_ATTACK, P_AENV_DECAY, P_AENV_SUSTAIN, P_AENV_RELEASE, P_AMP_ENV, P_AMP_LFO,
  // ---- keyboard tracking del filtro (sezione FILTER MOD) ----
  P_KBD_TRK,
  // ---- sequencer: tempo, lunghezza, transpose e, per ognuno dei 16 step, ottava (5 posizioni) e nota (12 posizioni) ----
  P_SEQ_TEMPO, P_SEQ_LEN, P_SEQ_TRANSPOSE,
  P_SEQ_OCT0, P_SEQ_OCT1, P_SEQ_OCT2, P_SEQ_OCT3, P_SEQ_OCT4, P_SEQ_OCT5, P_SEQ_OCT6, P_SEQ_OCT7, P_SEQ_OCT8, P_SEQ_OCT9, P_SEQ_OCT10, P_SEQ_OCT11, P_SEQ_OCT12, P_SEQ_OCT13, P_SEQ_OCT14, P_SEQ_OCT15,
  P_SEQ_NOTE0, P_SEQ_NOTE1, P_SEQ_NOTE2, P_SEQ_NOTE3, P_SEQ_NOTE4, P_SEQ_NOTE5, P_SEQ_NOTE6, P_SEQ_NOTE7, P_SEQ_NOTE8, P_SEQ_NOTE9, P_SEQ_NOTE10, P_SEQ_NOTE11, P_SEQ_NOTE12, P_SEQ_NOTE13, P_SEQ_NOTE14, P_SEQ_NOTE15,
  // ---- aggiunti per i pannelli dei synth anni '80 (SETTINGS -> SYNTH MODEL), in fondo: i preset vecchi restano validi e li prendono al predefinito ----
  P_SYNC,      // OSC SYNC: il VCO1 riparte a ogni giro del VCO2 (hard sync, come OSC A SYNC del Prophet-5)
  P_PM_FENV,   // POLY-MOD FILT ENV: l'inviluppo del filtro alza il pitch del VCO1 (Prophet-5)
  // ---- PROPHET-5: i tasti e le manopole del suo pannello che il DG-SYNTH non ha (il motore li usa solo con il modello PROPHET-5) ----
  P_A_SAW, P_A_SQR,                    // OSCILLATOR A, SHAPE: dente di sega e quadra, accendibili insieme
  P_B_SAW, P_B_TRI, P_B_SQR,           // OSCILLATOR B, SHAPE: dente di sega, triangolo, quadra
  P_PW_B, P_B_LOFREQ, P_B_KBD,         // OSCILLATOR B: PULSE WIDTH, LO FREQ (diventa lentissimo), KEYBOARD (spento = non segue i tasti)
  P_PM_FREQA, P_PM_PWA, P_PM_FILT,     // POLY-MOD, DESTINATION: FREQ A, PW A, FILTER
  P_LFO_SAW, P_LFO_TRI, P_LFO_SQR,     // LFO, SHAPE
  P_LFO_AMT,                           // LFO, INITIAL AMOUNT (la rotella di modulazione si aggiunge)
  P_WM_MIX,                            // WHEEL-MOD, SOURCE MIX: LFO <-> NOISE
  P_WM_FREQA, P_WM_FREQB, P_WM_PWA, P_WM_PWB, P_WM_FILT,   // WHEEL-MOD, DESTINATION
  P_REL_ON,                            // RELEASE: spento = le note si chiudono subito al rilascio del tasto
  P_VINTAGE,                           // VINTAGE: quanto le voci sono diverse e instabili
  P_COUNT  // = 119
};

enum Curve : uint8_t {
  C_LINEAR,  // min + (max-min) * n   (con detent opzionale al centro)
  C_EXP,     // min * (max/min)^n     (tempi, frequenze)
  C_QUAD,    // min + (max-min) * n^2 (livelli audio, profondita' di modulazione)
  C_STEP     // posizioni discrete: restituisce l'indice 0..steps-1
};

struct ParamDef {
  const char* name;
  float minV, maxV;
  Curve curve;
  uint8_t steps;   // solo C_STEP (2 = interruttore)
  float defNorm;   // default normalizzato
  bool detent;     // zona piatta al centro (controlli bipolari)
};

static const ParamDef PARAMS[P_COUNT] = {
  // name              min      max      curve      steps def      detent
  {"osc1 range",       0,       3,       C_STEP,    4,   2.f/3.f,  false},  // 32',16',8',4'
  {"osc1 wave",        0,       2,       C_STEP,    3,   0.5f,     false},  // tri, saw, pulse
  {"osc2 range",       0,       3,       C_STEP,    4,   2.f/3.f,  false},
  {"osc2 wave",        0,       2,       C_STEP,    3,   0.5f,     false},
  {"osc2 tune",        -12.f,   12.f,    C_LINEAR,  0,   0.5f,     true },  // semitoni
  {"master tune",      -100.f,  100.f,   C_LINEAR,  0,   0.5f,     true },  // cent
  {"pulse width",      0,       1,       C_LINEAR,  0,   0.5f,     false},  // larghezza base 5-95%
  {"pwm depth",        0,       1,       C_QUAD,    0,   0.f,      false},  // quanto l'LFO muove la larghezza
  {"sub osc",          0,       3,       C_STEP,    4,   0.f,      false},  // off, -1, -2, -2 pulse
  {"glide",            0.002f,  2.f,     C_EXP,     0,   0.f,      false},  // n<0.01 => 0 (vedi engine)
  {"lfo > pitch",      0,       12.f,    C_QUAD,    0,   0.f,      false},  // semitoni
  {"cross-mod",        0,       1,       C_QUAD,    0,   0.f,      false},
  {"lfo wave",         0,       3,       C_STEP,    4,   0.f,      false},  // 0 tri, 1 S/H (valori casuali), 2 ramp su, 3 ramp giu: S/H e' in seconda posizione perche' cosi' i valori salvati
                                                                               // delle altre forme (0, 0.5, 1 a 3 posizioni) restano esattamente le stesse posizioni (0, 2, 3 a 4 posizioni)
  {"lfo rate",         0.05f,   30.f,    C_EXP,     0,   0.72f,    false},  // Hz (~5 Hz)
  {"cutoff",           20.f,    18000.f, C_EXP,     0,   0.677f,   false},  // Hz (~2 kHz)
  {"resonance",        0,       1,       C_LINEAR,  0,   0.2f,     false},
  {"filter mode",      0,       2,       C_STEP,    3,   0.5f,     false},  // NON PIU' SUL PANNELLO: il filtro e' sempre il MOOG a scala (24 dB). 0 e 1 = MOOG; 2 = passa-banda, conservato solo per i
                                                                               // preset che lo usavano (nessun controllo per sceglierlo). La posizione resta per non cambiare il formato dei file.
  {"filter env",       -5.f,    5.f,     C_LINEAR,  0,   0.5f,     true },  // ottave
  {"filter lfo",       0,       3.f,     C_LINEAR,  0,   0.f,      false},  // ottave
  {"attack",           0.001f,  5.f,     C_EXP,     0,   0.189f,   false},  // s
  {"decay",            0.001f,  5.f,     C_EXP,     0,   0.67f,    false},  // s
  {"sustain",          0,       1,       C_LINEAR,  0,   0.7f,     false},
  {"release",          0.001f,  8.f,     C_EXP,     0,   0.59f,    false},  // s
  {"env mode (unused)", 0,     1,       C_STEP,    2,   0.f,      false},  // non piu' usato: l'inviluppo e' sempre ADSR (la posizione resta per i preset vecchi)
  {"amp mode (unused)", 0,     1,       C_STEP,    2,   0.f,      false},  // non piu' usato: sostituito da AMP ENV (la posizione resta per i preset vecchi)
  {"gate on (unused)", 0,       1,       C_STEP,    2,   0.f,      false},  // riservato: tolto dal pannello, ignorato dal motore
  {"mix osc1",         0,       1,       C_QUAD,    0,   0.9f,     false},
  {"mix osc2",         0,       1,       C_QUAD,    0,   0.f,      false},
  {"mix sub",          0,       1,       C_QUAD,    0,   0.f,      false},
  {"mix noise",        0,       1,       C_QUAD,    0,   0.f,      false},
  {"out level",        0,       1,       C_QUAD,    0,   0.84f,    false},  // uscita I2S esterna
  {"speaker level",    0,       1,       C_QUAD,    0,   0.55f,    false},  // altoparlante della scheda
  {"voices",           0,       2,       C_STEP,    3,   0.f,      false},  // 0 mono, 1 unison, 2 poly
  // ---- effetti ----
  {"reverb on",        0,       1,       C_STEP,    2,   0.f,      false},
  {"reverb size",      0,       1,       C_LINEAR,  0,   0.6f,     false},
  {"reverb damp",      0,       1,       C_LINEAR,  0,   0.5f,     false},
  {"reverb mix",       0,       1,       C_LINEAR,  0,   0.3f,     false},
  {"echo on",          0,       1,       C_STEP,    2,   0.f,      false},
  {"echo time",        0.03f,   0.8f,    C_EXP,     0,   0.7f,     false},  // s
  {"echo feedback",    0,       0.92f,   C_LINEAR,  0,   0.45f,    false},
  {"echo tone",        800.f,   12000.f, C_EXP,     0,   0.65f,    false},  // Hz, filtro nel feedback
  {"echo mix",         0,       1,       C_LINEAR,  0,   0.3f,     false},
  {"echo ping-pong",   0,       1,       C_STEP,    2,   0.f,      false},
  {"flanger on",       0,       1,       C_STEP,    2,   0.f,      false},
  {"flanger rate",     0.05f,   5.f,     C_EXP,     0,   0.45f,    false},  // Hz
  {"flanger depth",    0,       1,       C_LINEAR,  0,   0.6f,     false},
  {"flanger feedback", -0.9f,   0.9f,    C_LINEAR,  0,   0.78f,    false},
  {"flanger mix",      0,       1,       C_LINEAR,  0,   0.5f,     false},
  {"chorus on",        0,       1,       C_STEP,    2,   0.f,      false},
  {"chorus rate",      0.1f,    4.f,     C_EXP,     0,   0.4f,     false},  // Hz
  {"chorus depth",     0,       1,       C_LINEAR,  0,   0.5f,     false},
  {"chorus mix",       0,       1,       C_LINEAR,  0,   0.5f,     false},
  // ---- inviluppo dell'amplificatore ----
  {"amp attack",       0.001f,  5.f,     C_EXP,     0,   0.189f,   false},  // s
  {"amp decay",        0.001f,  5.f,     C_EXP,     0,   0.67f,    false},  // s
  {"amp sustain",      0,       1,       C_LINEAR,  0,   0.7f,     false},
  {"amp release",      0.001f,  8.f,     C_EXP,     0,   0.59f,    false},  // s
  {"amp env",          0,       1,       C_LINEAR,  0,   1.f,      false},  // 0 = solo gate (apre e chiude), 1 = inviluppo completo
  {"amp lfo",          0,       1,       C_QUAD,    0,   0.f,      false},  // profondita' del tremolo
  {"kbd tracking",     0,       1,       C_LINEAR,  0,   0.f,      false},  // 0 = il cutoff non segue le note, 1 = lo segue di un'ottava per ottava (riferimento: Do4)
  // ---- sequencer (pagina SEQUENCER): fanno parte del preset, quindi ogni suono porta con se' la sua sequenza ----
  {"seq tempo",        30.f,    300.f,   C_EXP,     0,   0.6690f,   false},  // BPM (ogni step e' una semicroma): 140 BPM
  {"seq length",       0,       1,       C_STEP,    16,  1.f,      false},  // numero di step 1..16 (le posizioni sono 0..15): 16
  {"seq transpose",    0,       1,       C_STEP,    2,   1.f,      false},  // 0 = note come impostate, 1 = la sequenza si trasporta con l'ultimo tasto premuto: ON
  {"seq oct 1",       0,       1,       C_STEP,    6,   0.4000f,   false},  // 0 = OFF (pausa), poi le ottave 2..6
  {"seq oct 2",       0,       1,       C_STEP,    6,   0.6000f,   false},  // 0 = OFF (pausa), poi le ottave 2..6
  {"seq oct 3",       0,       1,       C_STEP,    6,   0.4000f,   false},  // 0 = OFF (pausa), poi le ottave 2..6
  {"seq oct 4",       0,       1,       C_STEP,    6,   0.4000f,   false},  // 0 = OFF (pausa), poi le ottave 2..6
  {"seq oct 5",       0,       1,       C_STEP,    6,   0.6000f,   false},  // 0 = OFF (pausa), poi le ottave 2..6
  {"seq oct 6",       0,       1,       C_STEP,    6,   0.4000f,   false},  // 0 = OFF (pausa), poi le ottave 2..6
  {"seq oct 7",       0,       1,       C_STEP,    6,   0.4000f,   false},  // 0 = OFF (pausa), poi le ottave 2..6
  {"seq oct 8",       0,       1,       C_STEP,    6,   0.4000f,   false},  // 0 = OFF (pausa), poi le ottave 2..6
  {"seq oct 9",       0,       1,       C_STEP,    6,   0.6000f,   false},  // 0 = OFF (pausa), poi le ottave 2..6
  {"seq oct 10",      0,       1,       C_STEP,    6,   0.4000f,   false},  // 0 = OFF (pausa), poi le ottave 2..6
  {"seq oct 11",      0,       1,       C_STEP,    6,   0.4000f,   false},  // 0 = OFF (pausa), poi le ottave 2..6
  {"seq oct 12",      0,       1,       C_STEP,    6,   0.4000f,   false},  // 0 = OFF (pausa), poi le ottave 2..6
  {"seq oct 13",      0,       1,       C_STEP,    6,   0.4000f,   false},  // 0 = OFF (pausa), poi le ottave 2..6
  {"seq oct 14",      0,       1,       C_STEP,    6,   0.4000f,   false},  // 0 = OFF (pausa), poi le ottave 2..6
  {"seq oct 15",      0,       1,       C_STEP,    6,   0.4000f,   false},  // 0 = OFF (pausa), poi le ottave 2..6
  {"seq oct 16",      0,       1,       C_STEP,    6,   0.6000f,   false},  // 0 = OFF (pausa), poi le ottave 2..6
  {"seq note 1",      0,       1,       C_STEP,    12,  0.0000f,   false},
  {"seq note 2",      0,       1,       C_STEP,    12,  0.0000f,   false},
  {"seq note 3",      0,       1,       C_STEP,    12,  0.0000f,   false},
  {"seq note 4",      0,       1,       C_STEP,    12,  0.0000f,   false},
  {"seq note 5",      0,       1,       C_STEP,    12,  0.0000f,   false},
  {"seq note 6",      0,       1,       C_STEP,    12,  0.0000f,   false},
  {"seq note 7",      0,       1,       C_STEP,    12,  0.9091f,   false},
  {"seq note 8",      0,       1,       C_STEP,    12,  0.0000f,   false},
  {"seq note 9",      0,       1,       C_STEP,    12,  0.0000f,   false},
  {"seq note 10",     0,       1,       C_STEP,    12,  0.9091f,   false},
  {"seq note 11",     0,       1,       C_STEP,    12,  0.6364f,   false},
  {"seq note 12",     0,       1,       C_STEP,    12,  0.9091f,   false},
  {"seq note 13",     0,       1,       C_STEP,    12,  0.0000f,   false},
  {"seq note 14",     0,       1,       C_STEP,    12,  0.6364f,   false},
  {"seq note 15",     0,       1,       C_STEP,    12,  0.9091f,   false},
  {"seq note 16",     0,       1,       C_STEP,    12,  0.0000f,   false},
  // ---- pannelli dei synth anni '80 ----
  {"osc sync",         0,       1,       C_STEP,    2,   0.f,      false},  // OFF / ON
  {"poly-mod fenv",    0,       48.f,    C_QUAD,    0,   0.f,      false},  // semitoni di salita del VCO1 con l'inviluppo del filtro al massimo
  // ---- PROPHET-5 ----
  {"osc a saw",        0,       1,       C_STEP,    2,   1.f,      false},
  {"osc a square",     0,       1,       C_STEP,    2,   0.f,      false},
  {"osc b saw",        0,       1,       C_STEP,    2,   1.f,      false},
  {"osc b triangle",   0,       1,       C_STEP,    2,   0.f,      false},
  {"osc b square",     0,       1,       C_STEP,    2,   0.f,      false},
  {"osc b pw",         0,       1,       C_LINEAR,  0,   0.5f,     false},  // larghezza 5-95% come P_PW
  {"osc b lo freq",    0,       1,       C_STEP,    2,   0.f,      false},
  {"osc b keyboard",   0,       1,       C_STEP,    2,   1.f,      false},
  {"poly-mod freq a",  0,       1,       C_STEP,    2,   1.f,      false},
  {"poly-mod pw a",    0,       1,       C_STEP,    2,   0.f,      false},
  {"poly-mod filter",  0,       1,       C_STEP,    2,   0.f,      false},
  {"lfo saw",          0,       1,       C_STEP,    2,   0.f,      false},
  {"lfo triangle",     0,       1,       C_STEP,    2,   1.f,      false},
  {"lfo square",       0,       1,       C_STEP,    2,   0.f,      false},
  {"lfo amount",       0,       1,       C_LINEAR,  0,   0.f,      false},
  {"wheel source mix", 0,       1,       C_LINEAR,  0,   0.f,      false},  // 0 = LFO, 1 = NOISE
  {"wheel freq a",     0,       1,       C_STEP,    2,   0.f,      false},
  {"wheel freq b",     0,       1,       C_STEP,    2,   0.f,      false},
  {"wheel pw a",       0,       1,       C_STEP,    2,   0.f,      false},
  {"wheel pw b",       0,       1,       C_STEP,    2,   0.f,      false},
  {"wheel filter",     0,       1,       C_STEP,    2,   0.f,      false},
  {"release",          0,       1,       C_STEP,    2,   1.f,      false},
  {"vintage",          0,       1,       C_LINEAR,  0,   0.5f,     false},
};

// Il motore di sintesi usa i parametri prima di P_REV_ON e quelli dell'inviluppo AMP in fondo; quelli in mezzo sono degli effetti (pv_fx.h).
static const int P_ENGINE_COUNT = P_REV_ON;

// Normalizzato (0..1) -> valore fisico
inline float mapParam(ParamId id, float n) {
  const ParamDef& d = PARAMS[id];
  if (n < 0.f) n = 0.f;
  if (n > 1.f) n = 1.f;
  switch (d.curve) {
    case C_STEP:
      return (float)(int)(n * (float)(d.steps - 1) + 0.5f);
    case C_EXP:
      return d.minV * powf(d.maxV / d.minV, n);
    case C_QUAD:
      return d.minV + (d.maxV - d.minV) * n * n;
    default: {
      if (d.detent) {
        const float w = 0.03f;           // meta' larghezza della zona piatta
        float c = n - 0.5f;
        if (fabsf(c) < w) n = 0.5f;
        else n = 0.5f + (c > 0.f ? (c - w) : (c + w)) * 0.5f / (0.5f - w);
      }
      return d.minV + (d.maxV - d.minV) * n;
    }
  }
}

// MIDI CC: i parametri partono da CC 20. Si salta CC 64-69 (pedali sustain, portamento, sostenuto, soft, legato, hold 2):
// i parametri 0..43 stanno su CC 20..63, i successivi su CC 70..83 (gli ultimi sette: inviluppo AMP su CC 78..83 e keyboard tracking su CC 84). CC1 (mod wheel) -> LFO > pitch.
// CC 7 e' il volume generale e CC 85/86 il preset precedente/successivo (vedi pv_midi.h): nessuno e' occupato da un parametro.
static const uint8_t PV_CC_BASE = 20;
// CC del sequencer: 87 tempo, 88 lunghezza, 89 transpose. Le note e le ottave dei 32 step non hanno un CC.
static const uint8_t PV_CC_SEQ_TEMPO = 87, PV_CC_SEQ_LEN = 88, PV_CC_SEQ_TRANSPOSE = 89;
// CC del parametro, oppure -1 se non ne ha
inline int ccForParam(ParamId id) {
  if (id == P_SEQ_TEMPO) return PV_CC_SEQ_TEMPO;
  if (id == P_SEQ_LEN) return PV_CC_SEQ_LEN;
  if (id == P_SEQ_TRANSPOSE) return PV_CC_SEQ_TRANSPOSE;
  if (id >= P_SEQ_OCT0) return -1;
  int cc = PV_CC_BASE + id; if (cc >= 64) cc += 6; return cc;
}
// parametro comandato da un CC, oppure -1
inline int paramForCC(int cc) {
  if (cc == PV_CC_SEQ_TEMPO) return P_SEQ_TEMPO;
  if (cc == PV_CC_SEQ_LEN) return P_SEQ_LEN;
  if (cc == PV_CC_SEQ_TRANSPOSE) return P_SEQ_TRANSPOSE;
  if (cc >= 70) cc -= 6;
  else if (cc >= 64) return -1;
  int id = cc - PV_CC_BASE;
  return (id >= 0 && id <= P_KBD_TRK) ? id : -1;
}

}  // namespace pv

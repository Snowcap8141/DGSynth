// pv_seq.h - Sequencer a 16 step: genera una sequenza di note che suona il motore.
//
// Ogni step ha un'ottava (6 posizioni: OFF e le ottave Do2..Si6, nota base MIDI 36) e una nota (12 posizioni): con l'ottava su OFF lo step e'
// una pausa (il LED avanza, ma non suona niente). Lunghezza da 1 a 16 step, velocita' in BPM
// (ogni step e' una semicroma), e un TRANSPOSE: spento, la sequenza suona le note impostate; acceso, mentre il sequencer gira un tasto della
// tastiera MIDI trasporta la sequenza (il Do4, nota 60, la lascia com'e'; la trasposizione resta fino al tasto successivo).
// Indipendente dal framework: si guida con tick(millis) dal ciclo di controllo e si collega al MIDI con filterKey().
#pragma once
#include <stdint.h>
#include <math.h>
#include "pv_dsp.h"

namespace pvs {

static const int MAX_STEPS = 16;
static const int OCTAVES = 6, NOTES = 12;                        // 6 posizioni d'ottava: 0 = OFF (pausa), poi le ottave 2..6
static const int OCT_OFF = 0;
static const int BASE_NOTE = 36;        // nota MIDI della posizione ottava 0, nota Do (Do2)
static const int REF_NOTE = 60;         // con il transpose acceso questo tasto (Do4) suona la sequenza com'e'
static const float GATE = 0.6f;         // lunghezza della nota rispetto alla durata dello step
static const uint32_t MIN_GATE_MS = 15;

class Sequencer {
 public:
  // per i test: chiamata a ogni nota accesa/spenta (con l'istante), oltre al motore
  typedef void (*Hook)(bool on, uint8_t note, uint32_t now, void* user);
  void setHook(Hook h, void* user) { hook_ = h; hookUser_ = user; }
  void begin(pv::Engine* e) { eng_ = e; }

  // ---- lettura dei parametri (sono quelli del preset) ----
  int length() const { return 1 + idx(pv::P_SEQ_LEN, 16); }
  int octave(int s) const { return idx((pv::ParamId)(pv::P_SEQ_OCT0 + s), OCTAVES); }            // posizione: 0 = OFF, 1..5 = ottave 2..6
  int noteIndex(int s) const { return idx((pv::ParamId)(pv::P_SEQ_NOTE0 + s), NOTES); }
  bool isRest(int s) const { return octave(s) == OCT_OFF; }
  int baseNote(int s) const { return isRest(s) ? -1 : BASE_NOTE + 12 * (octave(s) - 1) + noteIndex(s); }   // nota MIDI impostata, senza transpose (-1 = pausa)
  bool transposeOn() const { return eng_->getParam(pv::P_SEQ_TRANSPOSE) > 0.5f; }
  float bpm() const { return 30.f * powf(10.f, eng_->getParam(pv::P_SEQ_TEMPO)); }                 // 30..300 (curva esponenziale)
  uint32_t stepMs() const { return (uint32_t)(60000.f / bpm() / 4.f + 0.5f); }
  int transposition() const { return trans_; }

  // ---- stato ----
  bool running() const { return running_; }
  int step() const { return running_ ? step_ : -1; }            // step in corso (-1 = fermo)
  int curNote() const { return noteOn_ ? curNote_ : -1; }

  void start(uint32_t now) {
    if (running_) return;
    running_ = true; step_ = -1; trans_ = 0; nextAt_ = now; noteOn_ = false;
  }
  void stop() {
    if (!running_) return;
    running_ = false;
    if (noteOn_) { off(curNote_, lastNow_); noteOn_ = false; }                                   // il rilascio dell'inviluppo si sente per intero
    step_ = -1;
  }
  void toggle(uint32_t now) { if (running_) stop(); else start(now); }

  // da chiamare spesso (ogni millisecondo circa)
  void tick(uint32_t now) {
    if (!running_) return;
    lastNow_ = now;
    if (noteOn_ && (int32_t)(now - offAt_) >= 0) { off(curNote_, now); noteOn_ = false; }
    if ((int32_t)(now - nextAt_) < 0) return;
    const uint32_t period = stepMs();
    const int len = length();
    step_ = (step_ + 1) % len;                                                                   // la lunghezza puo' cambiare mentre gira
    if (noteOn_) { off(curNote_, now); noteOn_ = false; }                                        // (con tempi molto veloci)
    nextAt_ += period;
    if ((int32_t)(now - nextAt_) > (int32_t)(2 * period)) nextAt_ = now + period;                 // in forte ritardo: si riparte senza rincorrere
    if (isRest(step_)) return;                                                                   // pausa: non suona niente (lo step conta comunque)
    int n = baseNote(step_) + (transposeOn() ? trans_ : 0);
    if (n < 0) n = 0;
    if (n > 127) n = 127;
    if (hook_) hook_(true, (uint8_t)n, now, hookUser_);
    eng_->noteOn((uint8_t)n, 100);
    curNote_ = n; noteOn_ = true;
    uint32_t gate = (uint32_t)((float)period * GATE);
    if (gate < MIN_GATE_MS) gate = MIN_GATE_MS;
    if (gate >= period) gate = period > 1 ? period - 1 : 1;
    offAt_ = now + gate;
  }

  // MIDI: true = il tasto e' stato assorbito (non va al motore). Con il transpose acceso e il sequencer in corso, il tasto trasporta la
  // sequenza; altrimenti la nota passa normalmente e il suo rilascio passa con lei.
  bool filterKey(uint8_t note, bool on) {
    if (note > 127) return false;
    if (on) {
      if (running_ && transposeOn()) { trans_ = (int)note - REF_NOTE; return true; }
      passed_[note] = true;
      return false;
    }
    if (passed_[note]) { passed_[note] = false; return false; }                                   // era una nota normale: si rilascia
    return true;                                                                                 // era un tasto di trasposizione: niente da rilasciare
  }


 private:
  void off(int n, uint32_t now) { if (hook_) hook_(false, (uint8_t)n, now, hookUser_); eng_->noteOff((uint8_t)n); }
  int idx(pv::ParamId id, int n) const {
    int i = (int)(eng_->getParam(id) * (float)(n - 1) + 0.5f);
    return i < 0 ? 0 : (i > n - 1 ? n - 1 : i);
  }
  pv::Engine* eng_ = nullptr;
  bool running_ = false, noteOn_ = false;
  int step_ = -1, curNote_ = 0, trans_ = 0;
  uint32_t nextAt_ = 0, offAt_ = 0, lastNow_ = 0;
  Hook hook_ = nullptr;
  void* hookUser_ = nullptr;
  bool passed_[128] = {};
};

}  // namespace pvs

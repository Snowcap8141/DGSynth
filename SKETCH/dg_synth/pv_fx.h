// pv_fx.h - Sezione effetti di DG-SYNTH: chorus -> flanger -> eco -> riverbero, in uscita dal motore.
// Indipendente da Arduino / ESP-IDF. Ingresso mono, uscita stereo.
//
// Memoria: le linee di ritardo (circa 450 KB a 48 kHz) non sono dentro l'oggetto: si passa un blocco di float a init()
// (sulla scheda va in PSRAM). memoryFloats() dice quanto serve.
//
// Ogni effetto ha un ON con rampa di 10 ms (niente clic). Spento = costo zero e le sue linee di ritardo si azzerano
// alla riaccensione. Con TUTTI gli effetti spenti l'uscita e' identica all'ingresso (mono su entrambi i canali).
//
//   chorus   : due linee modulate in quadratura (L/R), ritardo base 12 ms +/- 4 ms
//   flanger  : ritardo 0,6..3 ms modulato, feedback bipolare, L/R in quadratura
//   eco      : fino a 800 ms, feedback con filtro passa-basso (tone), normale o ping-pong. Il MIX e' un
//              BILANCIAMENTO a potenza costante: 0 = solo il segnale originale, meta' = uguale quantita' di
//              originale ed eco, 1 = solo l'eco
//   riverbero: schema Freeverb (8 comb + 4 allpass per canale), size = tempo di coda, damp = smorzamento acuti
#pragma once
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "pv_params.h"
#include "pv_dsp.h"      // fastExp2, PV_IRAM, PV_INL: stesse regole del motore (codice in IRAM, niente libreria matematica)

namespace pvfx {

enum { FX_CHORUS = 0, FX_FLANGER = 1, FX_ECHO = 2, FX_REVERB = 3, FX_COUNT = 4 };
static const int MAX_BLOCK = 128;

// Valori FISICI dei parametri degli effetti, ricavati da quelli normalizzati
struct FxParams {
  bool revOn = false;  float revSize = 0.6f, revDamp = 0.5f, revMix = 0.3f;
  bool echoOn = false; float echoTime = 0.3f, echoFb = 0.4f, echoTone = 6000.f, echoMix = 0.3f; bool echoPing = false;
  bool flgOn = false;  float flgRate = 0.4f, flgDepth = 0.6f, flgFb = 0.5f, flgMix = 0.5f;
  bool choOn = false;  float choRate = 0.4f, choDepth = 0.5f, choMix = 0.5f;

  // nrm: valori normalizzati 0..1 indicizzati con pv::ParamId (almeno P_COUNT elementi)
  void fromNorms(const float* nrm) {
    using namespace pv;
    revOn = nrm[P_REV_ON] > 0.5f;   revSize = mapParam(P_REV_SIZE, nrm[P_REV_SIZE]); revDamp = mapParam(P_REV_DAMP, nrm[P_REV_DAMP]); revMix = mapParam(P_REV_MIX, nrm[P_REV_MIX]);
    echoOn = nrm[P_ECHO_ON] > 0.5f; echoTime = mapParam(P_ECHO_TIME, nrm[P_ECHO_TIME]); echoFb = mapParam(P_ECHO_FB, nrm[P_ECHO_FB]);
    echoTone = mapParam(P_ECHO_TONE, nrm[P_ECHO_TONE]); echoMix = mapParam(P_ECHO_MIX, nrm[P_ECHO_MIX]); echoPing = nrm[P_ECHO_PING] > 0.5f;
    flgOn = nrm[P_FLG_ON] > 0.5f;   flgRate = mapParam(P_FLG_RATE, nrm[P_FLG_RATE]); flgDepth = mapParam(P_FLG_DEPTH, nrm[P_FLG_DEPTH]);
    flgFb = mapParam(P_FLG_FB, nrm[P_FLG_FB]); flgMix = mapParam(P_FLG_MIX, nrm[P_FLG_MIX]);
    choOn = nrm[P_CHO_ON] > 0.5f;   choRate = mapParam(P_CHO_RATE, nrm[P_CHO_RATE]); choDepth = mapParam(P_CHO_DEPTH, nrm[P_CHO_DEPTH]); choMix = mapParam(P_CHO_MIX, nrm[P_CHO_MIX]);
  }
  bool any() const { return revOn || echoOn || flgOn || choOn; }
};

namespace detail {
static const int COMB_TUNE[8] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};   // Freeverb, a 44,1 kHz
static const int AP_TUNE[4] = {556, 441, 341, 225};
static const int SPREAD = 23;
static inline int scaled(int base, float fs) { int n = (int)((float)base * fs / 44100.f + 0.5f); return n < 8 ? 8 : n; }
static inline int pow2ceil(int n) { int p = 8; while (p < n) p <<= 1; return p; }
static PV_INL float tri(float ph) { if (ph >= 1.f) ph -= 1.f; return ph < 0.5f ? ph * 4.f - 1.f : 3.f - ph * 4.f; }   // ph in [0,2): -1..1
static PV_INL float softClip(float x) {
  if (x > 3.f) return 1.f;
  if (x < -3.f) return -1.f;
  const float x2 = x * x;
  return x * (27.f + x2) / (27.f + 9.f * x2);
}
// lettura con interpolazione lineare, d = ritardo in campioni (frazionario) rispetto alla posizione di scrittura w
static PV_INL float readFrac(const float* b, int mask, int w, float d) {
  const float pos = (float)(w + mask + 1) - d;           // d < dimensione della linea: pos e' sempre positivo
  const int i0 = (int)pos;
  const float fr = pos - (float)i0;
  return b[i0 & mask] * (1.f - fr) + b[(i0 + 1) & mask] * fr;
}
static PV_INL float flush(float x) { return fabsf(x) < 1e-18f ? 0.f : x; }   // niente numeri denormali nei feedback
// sin(m * pi/2) per m in 0..1 senza libreria (errore < 4e-6): serve ai bilanciamenti a potenza costante
static PV_INL float sinQuarter(float m) {
  const float y = m * 1.5707963f, y2 = y * y;
  return y * (1.f + y2 * (-0.16666667f + y2 * (0.0083333333f + y2 * (-0.00019841270f + y2 * 0.0000027557319f))));
}
}  // namespace detail

class Effects {
 public:
  // quanti float servono per la frequenza di campionamento fs
  static size_t memoryFloats(float fs) {
    using namespace detail;
    size_t n = 0;
    for (int i = 0; i < 8; ++i) n += (size_t)scaled(COMB_TUNE[i], fs) + (size_t)scaled(COMB_TUNE[i] + SPREAD, fs);
    for (int i = 0; i < 4; ++i) n += (size_t)scaled(AP_TUNE[i], fs) + (size_t)scaled(AP_TUNE[i] + SPREAD, fs);
    n += 2 * ((size_t)(0.8f * fs) + 4);                          // eco
    n += 2 * (size_t)pow2ceil((int)(0.006f * fs) + 8);           // flanger
    n += 2 * (size_t)pow2ceil((int)(0.024f * fs) + 8);           // chorus
    return n;
  }

  bool init(float fs, float* mem, size_t memFloats) {
    using namespace detail;
    ok_ = false;
    if (!mem || memFloats < memoryFloats(fs)) return false;
    fs_ = fs;
    float* p = mem;
    for (int i = 0; i < 8; ++i) {
      cL_[i].n = scaled(COMB_TUNE[i], fs);              cL_[i].b = p; p += cL_[i].n;
      cR_[i].n = scaled(COMB_TUNE[i] + SPREAD, fs);     cR_[i].b = p; p += cR_[i].n;
    }
    for (int i = 0; i < 4; ++i) {
      aL_[i].n = scaled(AP_TUNE[i], fs);                aL_[i].b = p; p += aL_[i].n;
      aR_[i].n = scaled(AP_TUNE[i] + SPREAD, fs);       aR_[i].b = p; p += aR_[i].n;
    }
    echoN_ = (int)(0.8f * fs) + 4;
    eL_ = p; p += echoN_;
    eR_ = p; p += echoN_;
    flgN_ = pow2ceil((int)(0.006f * fs) + 8);
    fL_ = p; p += flgN_;
    fR_ = p; p += flgN_;
    choN_ = pow2ceil((int)(0.024f * fs) + 8);
    hL_ = p; p += choN_;
    hR_ = p; p += choN_;
    for (int i = 0; i < FX_COUNT; ++i) { running_[i] = false; wet_[i] = 0.f; }
    tSmooth_ = 0.3f * fs;
    ok_ = true;
    reset();
    return true;
  }

  bool ready() const { return ok_; }

  // azzera tutte le linee di ritardo
  void reset() {
    if (!ok_) return;
    clearChorus(); clearFlanger(); clearEcho(); clearReverb();
    for (int i = 0; i < FX_COUNT; ++i) { running_[i] = false; wet_[i] = 0.f; }
  }

  // in: mono. outL/outR: uscita (non possono coincidere con in). n <= MAX_BLOCK
  PV_IRAM void process(const float* in, float* outL, float* outR, int n, const FxParams& pIn) {
    if (!ok_ || n > MAX_BLOCK) { for (int i = 0; i < n; ++i) outL[i] = outR[i] = in[i]; return; }
    const bool on[FX_COUNT] = {pIn.choOn, pIn.flgOn, pIn.echoOn, pIn.revOn};
    // I valori continui seguono quelli richiesti con un filtro di circa 5 ms: un effetto che parte prende subito i suoi valori,
    // uno gia' in funzione si muove con dolcezza (feedback, mix, tempo di coda, smorzamento... senza clic ne' gradini).
    FxParams& p = cur_;
    p.revOn = pIn.revOn; p.echoOn = pIn.echoOn; p.flgOn = pIn.flgOn; p.choOn = pIn.choOn; p.echoPing = pIn.echoPing;
    const float k = 0.25f;
    auto sm = [&](float& c, float t, int fx) { if (!running_[fx]) c = t; else c += (t - c) * k; };   // fermo o in partenza: valori subito
    sm(p.revSize, pIn.revSize, FX_REVERB);   sm(p.revDamp, pIn.revDamp, FX_REVERB);   sm(p.revMix, pIn.revMix, FX_REVERB);
    sm(p.echoFb, pIn.echoFb, FX_ECHO);       sm(p.echoTone, pIn.echoTone, FX_ECHO);   sm(p.echoMix, pIn.echoMix, FX_ECHO);   p.echoTime = pIn.echoTime;
    sm(p.flgRate, pIn.flgRate, FX_FLANGER);  sm(p.flgDepth, pIn.flgDepth, FX_FLANGER); sm(p.flgFb, pIn.flgFb, FX_FLANGER);   sm(p.flgMix, pIn.flgMix, FX_FLANGER);
    sm(p.choRate, pIn.choRate, FX_CHORUS);   sm(p.choDepth, pIn.choDepth, FX_CHORUS); sm(p.choMix, pIn.choMix, FX_CHORUS);
    bool anyRun = false;
    for (int e = 0; e < FX_COUNT; ++e) {
      if (on[e] && !running_[e]) {                                                          // si accende: parte da buffer puliti
        clearOne(e); running_[e] = true; wet_[e] = 0.f;
        if (e == FX_ECHO) tSmooth_ = pIn.echoTime * fs_;                                    // e senza scivolare dal tempo di prima
        snapPrev(e, p);                                                                     // e i valori da cui parte la rampa sono quelli attuali
      }
      if (!on[e] && wet_[e] <= 0.0005f) running_[e] = false;                              // spento e rampa finita
      anyRun = anyRun || running_[e];
    }
    float L[MAX_BLOCK], R[MAX_BLOCK];
    for (int i = 0; i < n; ++i) { L[i] = in[i]; R[i] = in[i]; }
    if (!anyRun) { for (int i = 0; i < n; ++i) { outL[i] = L[i]; outR[i] = R[i]; } return; }

    float ramp[FX_COUNT][MAX_BLOCK];
    const float step = 1.f / (0.010f * fs_);
    for (int e = 0; e < FX_COUNT; ++e) {
      if (!running_[e]) continue;
      float w = wet_[e];
      for (int i = 0; i < n; ++i) {
        w += on[e] ? step : -step;
        if (w > 1.f) w = 1.f;
        if (w < 0.f) w = 0.f;
        ramp[e][i] = w;
      }
      wet_[e] = w;
    }
    if (running_[FX_CHORUS]) chorus(L, R, n, p, ramp[FX_CHORUS]);
    if (running_[FX_FLANGER]) flanger(L, R, n, p, ramp[FX_FLANGER]);
    if (running_[FX_ECHO]) echo(L, R, n, p, ramp[FX_ECHO]);
    if (running_[FX_REVERB]) reverb(L, R, n, p, ramp[FX_REVERB]);
    for (int i = 0; i < n; ++i) { outL[i] = detail::softClip(L[i]); outR[i] = detail::softClip(R[i]); }
  }

  bool running(int fx) const { return running_[fx]; }

  // allinea i "valori precedenti" di un effetto che parte, cosi' non c'e' rampa dal valore di prima
  void snapPrev(int e, const FxParams& p) {
    if (e == FX_CHORUS) chMixP_ = p.choMix;
    else if (e == FX_FLANGER) { flFbP_ = p.flgFb > 0.88f ? 0.88f : (p.flgFb < -0.88f ? -0.88f : p.flgFb); flMixP_ = p.flgMix; }
    else if (e == FX_ECHO) { ecFbP_ = p.echoFb > 0.95f ? 0.95f : p.echoFb; ecMixP_ = p.echoMix; }
    else { rvFbP_ = 0.7f + 0.28f * p.revSize; rvD1P_ = 0.4f * p.revDamp; rvMixP_ = p.revMix; }
  }

 private:
  struct Comb { float* b = nullptr; int n = 0, i = 0; float lp = 0.f; };
  struct Allpass { float* b = nullptr; int n = 0, i = 0; };

  static PV_INL float combProc(Comb& c, float in, float fb, float d1, float d2) {
    const float out = c.b[c.i];
    c.lp = detail::flush(out * d2 + c.lp * d1);
    c.b[c.i] = in + c.lp * fb;
    if (++c.i >= c.n) c.i = 0;
    return out;
  }
  static PV_INL float apProc(Allpass& a, float in) {
    const float bo = a.b[a.i];
    const float out = -in + bo;
    a.b[a.i] = in + bo * 0.5f;
    if (++a.i >= a.n) a.i = 0;
    return out;
  }

  void clearChorus() { memset(hL_, 0, sizeof(float) * choN_); memset(hR_, 0, sizeof(float) * choN_); hW_ = 0; }
  void clearFlanger() { memset(fL_, 0, sizeof(float) * flgN_); memset(fR_, 0, sizeof(float) * flgN_); fW_ = 0; }
  void clearEcho() { memset(eL_, 0, sizeof(float) * echoN_); memset(eR_, 0, sizeof(float) * echoN_); eW_ = 0; lpL_ = lpR_ = 0.f; }
  void clearReverb() {
    for (int i = 0; i < 8; ++i) { memset(cL_[i].b, 0, sizeof(float) * cL_[i].n); memset(cR_[i].b, 0, sizeof(float) * cR_[i].n); cL_[i].i = cR_[i].i = 0; cL_[i].lp = cR_[i].lp = 0.f; }
    for (int i = 0; i < 4; ++i) { memset(aL_[i].b, 0, sizeof(float) * aL_[i].n); memset(aR_[i].b, 0, sizeof(float) * aR_[i].n); aL_[i].i = aR_[i].i = 0; }
  }
  void clearOne(int e) { if (e == FX_CHORUS) clearChorus(); else if (e == FX_FLANGER) clearFlanger(); else if (e == FX_ECHO) clearEcho(); else clearReverb(); }

  // In ogni effetto i valori che moltiplicano il segnale (mix, feedback, smorzamento) non cambiano a gradini ogni blocco:
  // si passa dal valore del blocco precedente a quello nuovo con una rampa lineare campione per campione.
  PV_IRAM void chorus(float* L, float* R, int n, const FxParams& p, const float* wet) {
    using namespace detail;
    const int mask = choN_ - 1;
    const float inc = p.choRate / fs_;
    float mix = chMixP_;
    const float dMix = (p.choMix - chMixP_) / (float)n;
    for (int i = 0; i < n; ++i) {
      mix += dMix;
      hPh_ += inc; if (hPh_ >= 1.f) hPh_ -= 1.f;
      hL_[hW_] = L[i]; hR_[hW_] = R[i];
      const float dL = (0.012f + p.choDepth * 0.004f * tri(hPh_)) * fs_;
      const float dR = (0.012f + p.choDepth * 0.004f * tri(hPh_ + 0.25f)) * fs_;
      const float yL = readFrac(hL_, mask, hW_, dL);
      const float yR = readFrac(hR_, mask, hW_, dR);
      const float m = mix * wet[i];
      L[i] = L[i] * (1.f - 0.5f * m) + yL * 0.8f * m;
      R[i] = R[i] * (1.f - 0.5f * m) + yR * 0.8f * m;
      hW_ = (hW_ + 1) & mask;
    }
    chMixP_ = p.choMix;
  }

  PV_IRAM void flanger(float* L, float* R, int n, const FxParams& p, const float* wet) {
    using namespace detail;
    const int mask = flgN_ - 1;
    const float inc = p.flgRate / fs_;
    float fbT = p.flgFb;
    if (fbT > 0.88f) fbT = 0.88f;
    if (fbT < -0.88f) fbT = -0.88f;
    float fb = flFbP_, mix = flMixP_;
    const float dFb = (fbT - flFbP_) / (float)n, dMix = (p.flgMix - flMixP_) / (float)n;
    for (int i = 0; i < n; ++i) {
      fb += dFb; mix += dMix;
      fPh_ += inc; if (fPh_ >= 1.f) fPh_ -= 1.f;
      const float dL = (0.0006f + p.flgDepth * 0.0024f * (0.5f + 0.5f * tri(fPh_))) * fs_;
      const float dR = (0.0006f + p.flgDepth * 0.0024f * (0.5f + 0.5f * tri(fPh_ + 0.25f))) * fs_;
      const float yL = readFrac(fL_, mask, fW_, dL);
      const float yR = readFrac(fR_, mask, fW_, dR);
      fL_[fW_] = flush(L[i] + yL * fb);
      fR_[fW_] = flush(R[i] + yR * fb);
      const float m = mix * wet[i];
      const float comp = 1.f - 0.4f * fabsf(fb);                 // il feedback alza il livello: lo si compensa
      L[i] = L[i] * (1.f - 0.4f * m) + yL * 0.9f * m * comp;
      R[i] = R[i] * (1.f - 0.4f * m) + yR * 0.9f * m * comp;
      fW_ = (fW_ + 1) & mask;
    }
    flFbP_ = fbT; flMixP_ = p.flgMix;
  }

  PV_IRAM void echo(float* L, float* R, int n, const FxParams& p, const float* wet) {
    using namespace detail;
    const float tTarget = p.echoTime * fs_;
    const float a = pv::fastExpNeg(6.2831853f * p.echoTone / fs_);    // passa-basso a un polo nel feedback
    float fbT = p.echoFb;
    if (fbT > 0.95f) fbT = 0.95f;
    float fb = ecFbP_, mix = ecMixP_;
    const float dFb = (fbT - ecFbP_) / (float)n, dMix = (p.echoMix - ecMixP_) / (float)n;
    const float maxD = (float)(echoN_ - 3);
    for (int i = 0; i < n; ++i) {
      fb += dFb; mix += dMix;
      tSmooth_ += (tTarget - tSmooth_) * 0.0008f;               // il tempo cambia con dolcezza (effetto "nastro")
      float d = tSmooth_;
      if (d > maxD) d = maxD;
      if (d < 4.f) d = 4.f;
      const float x = 0.5f * (L[i] + R[i]);
      // linee circolari di lunghezza echoN_ (non potenza di 2): indice con modulo
      float pos = (float)eW_ - d; if (pos < 0.f) pos += (float)echoN_;
      int i0 = (int)pos; const float fr = pos - (float)i0;
      int i1 = i0 + 1; if (i1 >= echoN_) i1 = 0;
      const float dL = eL_[i0] * (1.f - fr) + eL_[i1] * fr;
      const float dR = eR_[i0] * (1.f - fr) + eR_[i1] * fr;
      lpL_ = flush(dL * (1.f - a) + lpL_ * a);
      lpR_ = flush(dR * (1.f - a) + lpR_ * a);
      if (p.echoPing) { eL_[eW_] = flush(x + lpR_ * fb); eR_[eW_] = flush(lpL_ * fb); }     // rimbalza tra destra e sinistra
      else            { eL_[eW_] = flush(x + lpL_ * fb); eR_[eW_] = flush(x + lpR_ * fb); }
      const float m = mix * wet[i];                          // 0 = solo originale, 1 = solo eco (con la rampa di accensione)
      const float gDry = sinQuarter(1.f - m), gWet = sinQuarter(m);        // cos e sin di m*pi/2: stessa potenza a ogni posizione
      L[i] = L[i] * gDry + dL * gWet;
      R[i] = R[i] * gDry + dR * gWet;
      if (++eW_ >= echoN_) eW_ = 0;
    }
    ecFbP_ = fbT; ecMixP_ = p.echoMix;
  }

  PV_IRAM void reverb(float* L, float* R, int n, const FxParams& p, const float* wet) {
    const float fbT = 0.7f + 0.28f * p.revSize;                 // 0,70 .. 0,98 (Freeverb: scaleroom/offsetroom)
    const float d1T = 0.4f * p.revDamp;                         // smorzamento degli acuti
    float fb = rvFbP_, d1 = rvD1P_, mix = rvMixP_;
    const float dFb = (fbT - rvFbP_) / (float)n, dD1 = (d1T - rvD1P_) / (float)n, dMix = (p.revMix - rvMixP_) / (float)n;
    for (int i = 0; i < n; ++i) {
      fb += dFb; d1 += dD1; mix += dMix;
      const float d2 = 1.f - d1;
      const float in = 0.5f * (L[i] + R[i]) * 0.03f;
      float sl = 0.f, sr = 0.f;
      for (int c = 0; c < 8; ++c) { sl += combProc(cL_[c], in, fb, d1, d2); sr += combProc(cR_[c], in, fb, d1, d2); }
      for (int a = 0; a < 4; ++a) { sl = apProc(aL_[a], sl); sr = apProc(aR_[a], sr); }
      const float m = mix * wet[i];
      L[i] = L[i] * (1.f - 0.35f * m) + sl * REV_GAIN * m;
      R[i] = R[i] * (1.f - 0.35f * m) + sr * REV_GAIN * m;
    }
    rvFbP_ = fbT; rvD1P_ = d1T; rvMixP_ = p.revMix;
  }

  static constexpr float REV_GAIN = 1.4f;

  float fs_ = 48000.f;
  bool ok_ = false;
  FxParams cur_;                       // parametri smussati in uso
  float chMixP_ = 0.f, flFbP_ = 0.f, flMixP_ = 0.f, ecFbP_ = 0.f, ecMixP_ = 0.f, rvFbP_ = 0.7f, rvD1P_ = 0.f, rvMixP_ = 0.f;   // valori del blocco precedente (per la rampa)
  bool running_[FX_COUNT];
  float wet_[FX_COUNT];

  Comb cL_[8], cR_[8];
  Allpass aL_[4], aR_[4];
  float *eL_ = nullptr, *eR_ = nullptr; int echoN_ = 0, eW_ = 0; float lpL_ = 0.f, lpR_ = 0.f, tSmooth_ = 0.f;
  float *fL_ = nullptr, *fR_ = nullptr; int flgN_ = 0, fW_ = 0; float fPh_ = 0.f;
  float *hL_ = nullptr, *hR_ = nullptr; int choN_ = 0, hW_ = 0; float hPh_ = 0.f;
};

}  // namespace pvfx

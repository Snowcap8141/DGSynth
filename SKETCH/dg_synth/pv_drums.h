// pv_drums.h - Batteria sintetizzata per il canale 10 dei file MIDI (mappa General MIDI): cassa, rullante, battimani, tom, charleston, piatti, rim, campanaccio.
// Prima il canale 10 suonava sul timbro del synth: ogni colpo diventava una nota intonata a caso. Nessun campione: tutto calcolato, 8 voci.
// Cassa e tom: seno con la frequenza che scende. Rullante: seno piu' rumore filtrato. Charleston e piatti: 6 onde quadre a frequenze non armoniche (il suono metallico delle batterie analogiche).
// trigger() si chiama dal task di controllo, process() dal task audio: passano da una coda senza blocchi. Senza voci attive process() non costa quasi niente.
// Indipendente dall'hardware: si prova su PC.
#pragma once
#include <stdint.h>
#include <math.h>
#include <atomic>
#include "pv_dsp.h"

namespace pvdrum {

enum Type : uint8_t { D_KICK = 0, D_SNARE, D_CLAP, D_TOM, D_HH_CLOSED, D_HH_OPEN, D_CRASH, D_RIDE, D_RIM, D_COWBELL, D_TYPES };
struct Patch { float tone, toneT, fRatio, fT, noise, noiseT, metal, metalT, hpHz, lpHz, level; };
// tone: seno (ampiezza, durata -60 dB); fRatio/fT: la frequenza parte da f x fRatio e scende in fT secondi; noise e metal: ampiezza e durata; hpHz, lpHz: filtro di rumore e metallo
static const Patch PATCH[D_TYPES] = {
  /* KICK   */ {1.00f, 0.34f, 3.40f, 0.030f, 0.16f, 0.012f, 0.00f, 0.00f, 1200.f, 9000.f, 0.80f},
  /* SNARE  */ {0.50f, 0.12f, 1.35f, 0.025f, 0.72f, 0.21f, 0.00f, 0.00f, 1400.f, 9500.f, 0.70f},
  /* CLAP   */ {0.00f, 0.00f, 1.00f, 0.010f, 1.00f, 0.20f, 0.00f, 0.00f, 900.f, 5200.f, 0.80f},
  /* TOM    */ {0.90f, 0.32f, 1.55f, 0.050f, 0.07f, 0.040f, 0.00f, 0.00f, 800.f, 6000.f, 0.72f},
  /* HH CL  */ {0.00f, 0.00f, 1.00f, 0.010f, 0.14f, 0.05f, 0.80f, 0.060f, 7000.f, 16000.f, 1.40f},
  /* HH OP  */ {0.00f, 0.00f, 1.00f, 0.010f, 0.14f, 0.32f, 0.80f, 0.42f, 6500.f, 16000.f, 1.20f},
  /* CRASH  */ {0.00f, 0.00f, 1.00f, 0.010f, 0.30f, 1.10f, 0.75f, 1.50f, 4200.f, 15000.f, 1.00f},
  /* RIDE   */ {0.00f, 0.00f, 1.00f, 0.010f, 0.08f, 0.40f, 0.70f, 0.95f, 5200.f, 14000.f, 0.90f},
  /* RIM    */ {0.55f, 0.025f, 1.00f, 0.010f, 0.40f, 0.012f, 0.00f, 0.00f, 1800.f, 9000.f, 0.60f},
  /* COWBELL*/ {0.60f, 0.16f, 1.00f, 0.010f, 0.00f, 0.00f, 0.30f, 0.14f, 700.f, 5000.f, 0.34f},
};
static const float METAL_HZ[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};       // frequenze non armoniche: moltiplicate, danno il metallo
static const int VOICES = 8;

class Kit {
 public:
  void init(float sr) {
    sr_ = sr;
    for (int t = 0; t < D_TYPES; ++t) {
      const Patch& p = PATCH[t];
      c_[t].toneK = decay(p.toneT); c_[t].noiseK = decay(p.noiseT); c_[t].metalK = decay(p.metalT); c_[t].fK = expf(-1.f / (p.fT * sr));
      c_[t].hpG = 1.f - expf(-6.2831853f * p.hpHz / sr); c_[t].lpG = 1.f - expf(-6.2831853f * p.lpHz / sr);
    }
    for (int i = 0; i < 6; ++i) metalInc_[i] = (uint32_t)(METAL_HZ[i] * 3.0f * 4294967296.f / sr);
    for (int i = 0; i < VOICES; ++i) v_[i].on = false;
    qh_.store(0); qt_.store(0);
  }
  // Un colpo: nota General MIDI e dinamica. nota 0 e dinamica 0 = taglia tutto (con una breve dissolvenza)
  void trigger(uint8_t note, uint8_t vel) {
    const uint8_t h = qh_.load(std::memory_order_relaxed), nx = (uint8_t)((h + 1) & 63);
    if (nx == qt_.load(std::memory_order_acquire)) return;   // coda piena: si perde un colpo, non una nota che resta accesa
    q_[h].note = note; q_[h].vel = vel;
    qh_.store(nx, std::memory_order_release);
  }
  // Somma la batteria ai due canali
  PV_IRAM void process(float* L, float* R, int n) {
    uint8_t t = qt_.load(std::memory_order_relaxed);
    while (t != qh_.load(std::memory_order_acquire)) { start(q_[t].note, q_[t].vel); t = (uint8_t)((t + 1) & 63); }
    qt_.store(t, std::memory_order_release);
    if (!active_) return;
    int alive = 0;
    for (int k = 0; k < VOICES; ++k) {
      V& v = v_[k];
      if (!v.on) continue;
      ++alive;
      render(v, L, R, n);
    }
    if (alive == 0) active_ = false;
  }
  bool busy() const { return active_; }
  int voicesOn() const { int c = 0; for (int k = 0; k < VOICES; ++k) if (v_[k].on) ++c; return c; }

 private:
  struct Coef { float toneK, noiseK, metalK, fK, hpG, lpG; };
  struct V {
    bool on = false, fading = false;
    uint8_t type = 0, note = 0;
    float tone = 0, noise = 0, metal = 0, f = 0, fEnd = 0, ph = 0, lp = 0, hp = 0, gain = 0, fade = 1.f, fadeK = 0.992f;
    uint32_t mph[6] = {0, 0, 0, 0, 0, 0}, t = 0;
  };
  struct Q { uint8_t note, vel; };
  static inline float expf(float x) { return exp(x); }
  float decay(float T) const { return T > 0.f ? expf(-6.9078f / (T * sr_)) : 0.f; }

  static inline Type typeOf(uint8_t n, float* hz) {
    *hz = 100.f;
    switch (n) {
      case 35: *hz = 50.f; return D_KICK;
      case 36: *hz = 54.f; return D_KICK;
      case 37: return D_RIM;
      case 38: *hz = 185.f; return D_SNARE;
      case 40: *hz = 205.f; return D_SNARE;
      case 39: return D_CLAP;
      case 41: *hz = 78.f; return D_TOM;
      case 43: *hz = 92.f; return D_TOM;
      case 45: *hz = 108.f; return D_TOM;
      case 47: *hz = 128.f; return D_TOM;
      case 48: *hz = 150.f; return D_TOM;
      case 50: *hz = 176.f; return D_TOM;
      case 42: case 44: return D_HH_CLOSED;
      case 46: return D_HH_OPEN;
      case 49: case 52: case 55: case 57: return D_CRASH;
      case 51: case 53: case 59: return D_RIDE;
      case 56: *hz = 800.f; return D_COWBELL;
      case 54: case 69: case 70: case 82: return D_HH_CLOSED;   // tamburello, cabasa, maracas: un colpo corto e metallico
      default: *hz = 300.f + (float)n * 8.f; return D_RIM;      // le altre percussioni: un colpo breve con un po' di intonazione
    }
  }
  PV_IRAM void start(uint8_t note, uint8_t vel) {
    if (note == 0 && vel == 0) { for (int k = 0; k < VOICES; ++k) if (v_[k].on) { v_[k].fading = true; v_[k].fadeK = 0.992f; } return; }
    float hz; const Type ty = typeOf(note, &hz);
    if (ty == D_HH_CLOSED) for (int k = 0; k < VOICES; ++k) if (v_[k].on && v_[k].type == D_HH_OPEN) v_[k].fading = true;   // il charleston che si chiude ferma quello aperto
    // Lo stesso strumento colpito di nuovo mentre suona ancora: il colpo vecchio si chiude in pochi ms e quello nuovo riparte da capo (come nelle batterie
    // elettroniche: il suono si "riarma" invece di sovrapporsi). La breve dissolvenza evita il clic
    for (int k = 0; k < VOICES; ++k) if (v_[k].on && !v_[k].fading && v_[k].note == note) { v_[k].fading = true; v_[k].fadeK = 0.985f; }
    int slot = -1;
    for (int k = 0; k < VOICES && slot < 0; ++k) if (!v_[k].on) slot = k;
    if (slot < 0) {                                          // tutte occupate: si sacrifica la piu' debole (prima quelle che stanno gia' sfumando)
      float best = 1e9f;
      for (int k = 0; k < VOICES; ++k) { const float l = (v_[k].tone + v_[k].noise + v_[k].metal) * v_[k].fade * (v_[k].fading ? 0.01f : 1.f); if (l < best) { best = l; slot = k; } }
    }
    V& v = v_[slot];
    const Patch& p = PATCH[ty];
    const float g = (float)vel / 127.f;
    v.on = true; v.fading = false; v.fade = 1.f; v.fadeK = 0.992f; v.type = ty; v.note = note; v.t = 0;
    v.gain = (0.25f + 0.75f * g * g) * p.level;
    v.tone = p.tone; v.noise = p.noise; v.metal = p.metal;
    v.fEnd = hz / sr_; v.f = hz * p.fRatio / sr_; v.ph = 0.f; v.lp = 0.f; v.hp = 0.f;
    for (int i = 0; i < 6; ++i) v.mph[i] = rnd_ * (uint32_t)(i + 1);
    active_ = true;
  }
  PV_IRAM inline float noise() { rnd_ ^= rnd_ << 13; rnd_ ^= rnd_ >> 17; rnd_ ^= rnd_ << 5; return (float)(int32_t)rnd_ * 4.6566e-10f; }
  PV_IRAM void render(V& v, float* L, float* R, int n) {
    const Coef& c = c_[v.type];
    const bool isClap = v.type == D_CLAP;
    const uint32_t clapStep = (uint32_t)(sr_ * 0.011f), clapEnd = clapStep * 3u;
    for (int i = 0; i < n; ++i) {
      float raw = 0.f;
      if (v.noise > 0.0002f) {
        float nz = noise() * v.noise;
        if (isClap && v.t < clapEnd) nz *= 1.f - (float)(v.t % clapStep) / (float)clapStep;   // il battimani: tre colpetti ravvicinati, poi la coda
        raw += nz;
      }
      if (v.metal > 0.0002f) {
        int sum = 0;
        for (int m = 0; m < 6; ++m) { v.mph[m] += metalInc_[m]; sum += (v.mph[m] >> 31) ? 1 : -1; }
        raw += (float)sum * 0.1667f * v.metal;
      }
      v.lp += c.lpG * (raw - v.lp);                          // passa-banda: taglia gli acuti estremi e il corpo basso
      v.hp += c.hpG * (v.lp - v.hp);
      float s = v.lp - v.hp;
      if (v.tone > 0.0002f) {
        v.f = v.fEnd + (v.f - v.fEnd) * c.fK;
        v.ph += v.f;
        if (v.ph >= 1.f) v.ph -= 1.f;
        const float p = 2.f * v.ph - 1.f;                    // seno approssimato con una parabola: -1..1 e' un periodo intero
        s += (p < 0.f ? 4.f * p * (1.f + p) : 4.f * p * (1.f - p)) * v.tone;
      }
      v.tone *= c.toneK; v.noise *= c.noiseK; v.metal *= c.metalK;
      if (v.fading) v.fade *= v.fadeK;
      s *= v.gain * v.fade;
      L[i] += s; R[i] += s;
      ++v.t;
    }
    if ((v.tone < 0.0002f && v.noise < 0.0002f && v.metal < 0.0002f) || v.fade < 0.002f) v.on = false;
  }
  float sr_ = 48000.f;
  Coef c_[D_TYPES];
  uint32_t metalInc_[6];
  V v_[VOICES];
  uint32_t rnd_ = 0x7A3C91B5u;
  bool active_ = false;
  std::atomic<uint8_t> qh_{0}, qt_{0};
  Q q_[64];
};

static Kit kit;
static inline void trigger(uint8_t note, uint8_t vel) { kit.trigger(note, vel); }

}  // namespace pvdrum

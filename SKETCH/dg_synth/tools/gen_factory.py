#!/usr/bin/env python3
# gen_factory.py - genera pv_factory.h: i preset di fabbrica, slot 1..99.
#   slot 1..5   i preset dell'utente (tools/user_presets.txt, esportati dalla scheda), copiati tali e quali con tutti i 94 valori
#   slot 6..99  i 94 preset di fabbrica di presets_def.py (valori fisici -> normalizzati leggendo la tabella vera in pv_params.h)
# Uso:  python3 gen_factory.py <cartella con pv_params.h> <file di uscita pv_factory.h> [gains.json]
# gains.json (facoltativo) contiene il guadagno del mixer di ogni preset di fabbrica, calcolato da level.py per pareggiare il volume.
import sys, json, os, re, math
from presetlib import load_params, to_norm
import presets_def as D

KEY = dict(o1r="P_OSC1_RANGE", o1w="P_OSC1_WAVE", o2r="P_OSC2_RANGE", o2w="P_OSC2_WAVE", o2t="P_OSC2_TUNE", tune="P_MASTER_TUNE", pw="P_PW", pwm="P_PWM_DEPTH",
           sub="P_SUB", glide="P_GLIDE", vib="P_LFO_PITCH", xmod="P_CROSSMOD", lfow="P_LFO_WAVE", lfor="P_LFO_RATE", cut="P_CUTOFF", res="P_RES",
           fmode="P_FILT_MODE", fenv="P_FILT_ENV", flfo="P_FILT_LFO", kbd="P_KBD_TRK", fa="P_ATTACK", fd="P_DECAY", fs="P_SUSTAIN", fr="P_RELEASE",
           aa="P_AENV_ATTACK", ad="P_AENV_DECAY", as_="P_AENV_SUSTAIN", ar="P_AENV_RELEASE", aenv="P_AMP_ENV", atrem="P_AMP_LFO",
           m1="P_MIX_OSC1", m2="P_MIX_OSC2", ms="P_MIX_SUB", mn="P_MIX_NOISE", voices="P_POLY", bpm="P_SEQ_TEMPO", trans="P_SEQ_TRANSPOSE")
FX = dict(rev=("P_REV_ON", ["P_REV_SIZE", "P_REV_DAMP", "P_REV_MIX"]),
          echo=("P_ECHO_ON", ["P_ECHO_TIME", "P_ECHO_FB", "P_ECHO_TONE", "P_ECHO_MIX", "P_ECHO_PING"]),
          flg=("P_FLG_ON", ["P_FLG_RATE", "P_FLG_DEPTH", "P_FLG_FB", "P_FLG_MIX"]),
          cho=("P_CHO_ON", ["P_CHO_RATE", "P_CHO_DEPTH", "P_CHO_MIX"]))
VOICES = dict(mono=0, unison=1, poly=2)
MIX = ("m1", "m2", "ms", "mn")
NOTES = {'C': 0, 'C#': 1, 'D': 2, 'D#': 3, 'E': 4, 'F': 5, 'F#': 6, 'G': 7, 'G#': 8, 'A': 9, 'A#': 10, 'B': 11}
USER_SLOTS = 5

def parse_note(s):                      # 'A#3' -> (posizione del selettore d'ottava, indice della nota); le ottave 2..6 sono le posizioni 1..5
    m = re.match(r"^([A-G]#?)(\d)$", s)
    assert m, "nota non valida: %r" % (s,)
    octave = int(m.group(2)); assert 2 <= octave <= 6, s
    return octave - 1, NOTES[m.group(1)]

def build(ids, rows, name, kw, gain=1.0):
    idx = {n: i for i, n in enumerate(ids)}
    v = [r["dflt"] for r in rows]                       # valori normalizzati predefiniti (compresa la melodia predefinita del sequencer)
    phys = dict(D.BASE); phys.update({k: x for k, x in kw.items() if k in KEY})
    for k in MIX:                                       # guadagno di livellamento sul mixer (livelli 0..1, curva quadratica)
        phys[k] = min(1.0, phys[k] * gain)
    for k, x in phys.items():
        pid = idx[KEY[k]]
        if k == "voices": x = VOICES[x]
        if k == "pw": x = (x - 0.05) / 0.9              # il parametro e' la posizione 0..1: larghezza = 5% + 90% * n
        if k == "trans": x = 1 if x else 0
        v[pid] = to_norm(rows[pid], x)
    if "steps" in kw:                                   # sequenza propria del preset (None = pausa)
        steps = kw["steps"]; assert 1 <= len(steps) <= 16, name
        v[idx["P_SEQ_LEN"]] = (len(steps) - 1) / 15.0
        for i, s in enumerate(steps):
            if s is None: v[idx["P_SEQ_OCT0"] + i] = 0.0
            else:
                pos, nt = parse_note(s)
                v[idx["P_SEQ_OCT0"] + i] = pos / 5.0; v[idx["P_SEQ_NOTE0"] + i] = nt / 11.0
    for fx, (on, names) in FX.items():
        if fx in kw:
            v[idx[on]] = 1.0
            for pn, x in zip(names, kw[fx]):
                v[idx[pn]] = to_norm(rows[idx[pn]], float(x))
    return v

def fmtf(x):                                            # float C++ con 9 cifre significative (si rilegge identico)
    s = "%.9g" % x
    if "e" not in s and "." not in s: s += "."
    return s + "f"

def load_user(path):
    txt = open(path).read().split("\n"); out = []
    for i, l in enumerate(txt):
        m = re.match(r"PRESET (\d+) NAME (.*)", l)
        if m: out.append((int(m.group(1)), m.group(2).strip(), [float(x) for x in txt[i + 1][2:].split()]))
    return out

def main():
    src, out = sys.argv[1], sys.argv[2]
    gains = json.load(open(sys.argv[3])) if len(sys.argv) > 3 and os.path.exists(sys.argv[3]) else {}
    ids, rows = load_params(os.path.join(src, "pv_params.h"))
    n = len(ids)
    user = load_user(os.path.join(os.path.dirname(os.path.abspath(__file__)), "user_presets.txt"))
    assert [u[0] for u in user] == list(range(1, USER_SLOTS + 1)), [u[0] for u in user]
    lines = []
    for (slot, name, vals) in user:
        assert len(vals) == n and all(0.0 <= x <= 1.0 for x in vals), (slot, len(vals), n)
        lines.append('  {"%s", {%s}},' % (name, ", ".join(fmtf(x) for x in vals)))
    for (name, cat, kw) in D.PRESETS:
        vals = build(ids, rows, name, kw, gains.get(name, 1.0))
        assert len(vals) == n and all(0.0 <= x <= 1.0 for x in vals), name
        lines.append('  {"%s", {%s}},' % (name.replace('"', '\\"'), ", ".join(("%.4f" % x).rstrip("0").rstrip(".") + "f" if x not in (0.0, 1.0) else ("%d.f" % int(x)) for x in vals)))
    total = USER_SLOTS + len(D.PRESETS)
    with open(out, "w") as f:
        f.write(HEADER_TOP % (total, 1, total))
        f.write("static const int FIRST_SLOT = 1;\n")
        f.write("static const int COUNT = %d;                              // slot 1..%d\n" % (total, total))
        f.write("static const int NPARAMS = %d;                            // valori definiti da ogni preset (tutti i parametri attuali); se in futuro ce ne saranno altri restano al predefinito\n" % n)
        f.write("struct Entry { const char* name; float v[NPARAMS]; };      // valori normalizzati 0..1 nell'ordine di pv::ParamId\n")
        f.write("static const Entry TABLE[COUNT] = {\n" + "\n".join(lines) + "\n};\n")
        f.write(HEADER_INSTALL)
    print("scritto", out, "(%d preset: %d dell'utente + %d di fabbrica, %d parametri ciascuno)" % (total, USER_SLOTS, len(D.PRESETS), n))

HEADER_TOP = """// pv_factory.h - Preset di fabbrica: %d suoni negli slot %d..%d. I primi cinque hanno i valori dell'utente (BASS1, BASS2, MELODY, SQUARE, NOISE);
// gli slot 6..99 sono i preset di fabbrica scritti per il filtro MOOG (bassi, lead, pad, archi, ottoni, tastiere, pizzicati, campane, voci, ritmici,
// percussioni, effetti). GENERATO da tools/gen_factory.py a partire da tools/user_presets.txt e tools/presets_def.py: per cambiare un preset di fabbrica
// si modifica quel file e si rigenera, oppure (piu' semplice) lo si regola sullo strumento e lo si risalva nello stesso slot.
// I volumi OUT e SPK non fanno parte dei preset (valgono per tutto lo strumento).
#pragma once
#include "pv_preset.h"

namespace pvf {
"""

HEADER_INSTALL = """
// ---- scrittura nella memoria dei preset ----
struct InstallResult { int written; int failed; bool overwrote; };
typedef void (*ProgressFn)(int done, int total);

// Scrive i preset di fabbrica negli slot FIRST_SLOT..FIRST_SLOT+COUNT-1.
//  Tutti gli slot 1..99 sono trattati allo stesso modo (i primi cinque hanno i valori dell'utente, gli altri quelli di fabbrica):
//  - Uno slot mancante o danneggiato viene sempre scritto.
//  - overwriteOnce = true: la PRIMA volta (finche' il marcatore "version" non esiste) riscrive anche gli slot gia' occupati, tutti i 99,
//    poi crea il marcatore: dagli avvii successivi le modifiche fatte dall'utente restano. Per rifarlo si cambia "version".
//  - overwriteOnce = false: scrive solo gli slot che mancano.
// Il preset di fabbrica dello slot (1..99) preso DIRETTAMENTE dalla tabella nel firmware, senza scrivere niente in flash. false se lo slot non e' di fabbrica.
// E' quello che si usa per gli slot che l'utente non ha mai salvato: all'avvio non c'e' piu' nessuna scrittura di massa (99 file), che sulla scheda faceva scattare il watchdog,
// faceva lampeggiare lo schermo e, interrotta da un crash, lasciava una memoria a meta'. Un preset salvato dall'utente e' un file e ha la precedenza.
static inline bool lookup(int slot, pvp::Preset& p) {
  const int k = slot - FIRST_SLOT;
  if (k < 0 || k >= COUNT) return false;
  pvp::defaults(p, TABLE[k].name);
  for (int i = 0; i < NPARAMS && i < pv::P_COUNT; ++i) p.v[i] = TABLE[k].v[i];
  return true;
}

static inline InstallResult install(pvp::Store& st, bool overwriteOnce, int version, ProgressFn progress = nullptr) {
  InstallResult r = {0, 0, false};
  if (!st.available()) { r.failed = -1; return r; }
  r.overwrote = overwriteOnce && !st.hasMarker(version);
  pvp::Preset tmp, p;
  for (int k = 0; k < COUNT; ++k) {
    const int slot = FIRST_SLOT + k;
    if (r.overwrote || !st.read(slot, tmp)) {
      if (progress && r.written + r.failed == 0) progress(0, COUNT);              // sta per scrivere: chi ascolta puo' mostrare un messaggio
      pvp::defaults(p, TABLE[k].name);
      for (int i = 0; i < NPARAMS && i < pv::P_COUNT; ++i) p.v[i] = TABLE[k].v[i];   // il resto (eventuali parametri nuovi) resta al valore predefinito
      if (st.write(slot, p)) ++r.written; else ++r.failed;
    }
    if (progress && r.written + r.failed > 0) progress(k + 1, COUNT);
  }
  if (r.overwrote && r.failed == 0) st.setMarker(version);       // se qualche scrittura e' fallita si riprovera' al prossimo avvio
  return r;
}

// FACTORY RESET (menu SETTINGS): riscrive SEMPRE tutti i 99 slot con i preset di fabbrica, anche quelli occupati o modificati dall'utente.
static inline InstallResult restoreAll(pvp::Store& st, int version, ProgressFn progress = nullptr) {
  InstallResult r = {0, 0, true};
  if (!st.available()) { r.failed = -1; return r; }
  pvp::Preset p;
  if (progress) progress(0, COUNT);
  for (int k = 0; k < COUNT; ++k) {
    pvp::defaults(p, TABLE[k].name);
    for (int i = 0; i < NPARAMS && i < pv::P_COUNT; ++i) p.v[i] = TABLE[k].v[i];
    if (st.write(FIRST_SLOT + k, p)) ++r.written; else ++r.failed;
    if (progress) progress(k + 1, COUNT);
  }
  if (r.failed == 0) st.setMarker(version);                      // i preset sono quelli di questa versione: all'avvio non si riscrivono
  return r;
}

}  // namespace pvf
"""

if __name__ == "__main__":
    main()

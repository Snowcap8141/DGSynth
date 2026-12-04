#!/usr/bin/env python3
# gen_factory_p5.py - genera pv_factory_p5.h: i preset di fabbrica del modello PROPHET-5 (memoria propria, slot 1..N), da presets_p5.py.
# Usa la stessa conversione dei preset del DG-SYNTH (gen_factory.build: valori fisici -> normalizzati leggendo la tabella vera in pv_params.h),
# con in piu' le chiavi del Prophet-5: sync (OSC A SYNC) e pmf (POLY-MOD FIL ENV, semitoni).
# Uso:  python gen_factory_p5.py <cartella con pv_params.h> <uscita pv_factory_p5.h> [gains_p5.json]
# gains_p5.json (facoltativo): guadagno del mixer di ogni preset per pareggiare il volume (lo scrive level_p5.py).
import sys, os, json
import gen_factory as G
from presetlib import load_params
import presets_p5 as P

G.KEY.update(sync="P_SYNC", pmf="P_PM_FENV",
             asaw="P_A_SAW", asqr="P_A_SQR", bsaw="P_B_SAW", btri="P_B_TRI", bsqr="P_B_SQR", pwb="P_PW_B", blo="P_B_LOFREQ", bkbd="P_B_KBD",
             pfa="P_PM_FREQA", ppa="P_PM_PWA", pfl="P_PM_FILT", lsaw="P_LFO_SAW", ltri="P_LFO_TRI", lsqr="P_LFO_SQR", lamt="P_LFO_AMT",
             wmix="P_WM_MIX", wfa="P_WM_FREQA", wfb="P_WM_FREQB", wpa="P_WM_PWA", wpb="P_WM_PWB", wfl="P_WM_FILT", rel="P_REL_ON", vint="P_VINTAGE")

def to_p5(name, kw):
    """Le chiavi del DG-SYNTH (forma d'onda a selettore, vibrato, PWM, LFO sul filtro) diventano i tasti del Prophet-5.
    Il Prophet-5 ha UNA quantita' di modulazione (INITIAL AMOUNT) per tutte le destinazioni: si prende quella del vibrato, se c'e', poi del filtro, poi della PWM."""
    k = dict(kw)
    if "asaw" not in k and "asqr" not in k:
        w = k.get("o1w", 1)
        assert w in (1, 2), "%s: l'oscillatore A del Prophet-5 non ha il triangolo" % name
        k["asaw"], k["asqr"] = (1, 0) if w == 1 else (0, 1)
    if not any(x in k for x in ("bsaw", "btri", "bsqr")):
        w = k.get("o2w", 1)
        k["bsaw"], k["btri"], k["bsqr"] = int(w == 1), int(w == 0), int(w == 2)
    if "pwb" not in k:
        k["pwb"] = k.get("pw", 0.5)
    k["pwb"] = (k["pwb"] - 0.05) / 0.9                     # come "pw": il parametro e' la posizione 0..1 (larghezza 5..95%)
    if "lamt" not in k:
        vib, flfo, pwm = k.get("vib", 0), k.get("flfo", 0), k.get("pwm", 0)
        if vib > 0:  k["lamt"] = min(1.0, (vib / 12.0) ** 0.5); k["wfa"] = 1; k["wfb"] = 1
        elif flfo > 0: k["lamt"] = min(1.0, flfo / 3.0); k["wfl"] = 1
        elif pwm > 0: k["lamt"] = min(1.0, pwm); k["wpa"] = 1; k["wpb"] = int(k.get("bsqr", 0) == 1)
        if vib > 0 and pwm > 0: k["wpa"] = 1                  # stessa quantita' per entrambe
        if (vib > 0 or flfo > 0 or pwm > 0) and not any(x in k for x in ("lsaw", "ltri", "lsqr", "wmix")):
            lw = k.get("lfow", 0)
            if lw == 1: k["wmix"] = 1.0                       # S/H: sul Prophet-5 il "casuale" e' il rumore
            elif lw in (2, 3): k["lsaw"] = 1; k["ltri"] = 0
    for x in ("vib", "flfo", "pwm", "lfow", "o1w", "o2w"):    # nel modello PROPHET-5 questi del DG-SYNTH non contano: al predefinito
        k.pop(x, None)
    return k

def fmt(x):
    if x in (0.0, 1.0): return "%d.f" % int(x)
    return ("%.4f" % x).rstrip("0").rstrip(".") + "f"

def main():
    src, out = sys.argv[1], sys.argv[2]
    gains = json.load(open(sys.argv[3])) if len(sys.argv) > 3 and os.path.exists(sys.argv[3]) else {}
    ids, rows = load_params(os.path.join(src, "pv_params.h"))
    n = len(ids)
    lines = []
    for (name, cat, kw) in P.PRESETS:
        vals = G.build(ids, rows, name, to_p5(name, kw), gains.get(name, 1.0))
        assert len(vals) == n and all(0.0 <= x <= 1.0 for x in vals), name
        lines.append('  {"%s", {%s}},' % (name.replace('"', '\\"'), ", ".join(fmt(x) for x in vals)))
    with open(out, "w", newline="\n") as f:
        f.write(TOP % len(P.PRESETS))
        f.write("static const int COUNT = %d;                              // slot 1..%d\n" % (len(P.PRESETS), len(P.PRESETS)))
        f.write("static const int NPARAMS = %d;                            // valori di ogni preset; parametri aggiunti in futuro restano al predefinito\n" % n)
        f.write("struct Entry { const char* name; float v[NPARAMS]; };      // valori normalizzati 0..1 nell'ordine di pv::ParamId\n")
        f.write("static const Entry TABLE[COUNT] = {\n" + "\n".join(lines) + "\n};\n")
        f.write(BOTTOM)
    print("scritto", out, "(%d preset, %d parametri ciascuno)" % (len(P.PRESETS), n))

TOP = """// pv_factory_p5.h - Preset di fabbrica del modello PROPHET-5 (SETTINGS -> SYNTH MODEL): %d suoni nella sua memoria (slot 1..), separata da quella del DG-SYNTH.
// GENERATO da tools/gen_factory_p5.py a partire da tools/presets_p5.py: per cambiarli si modifica quel file e si rigenera, oppure si regola il suono sullo
// strumento e lo si risalva nello stesso slot (il file salvato ha la precedenza). I volumi OUT e SPK non fanno parte dei preset.
#pragma once
#include "pv_preset.h"

namespace pvf5 {
"""

BOTTOM = """
// Il preset di fabbrica dello slot preso dalla tabella nel firmware. false se lo slot non ha un preset di fabbrica (resta vuoto)
static inline bool lookup(int slot, pvp::Preset& p) {
  const int k = slot - 1;
  if (k < 0 || k >= COUNT) return false;
  pvp::defaults(p, TABLE[k].name);
  for (int i = 0; i < NPARAMS && i < pv::P_COUNT; ++i) p.v[i] = TABLE[k].v[i];
  return true;
}

}  // namespace pvf5
"""

if __name__ == "__main__":
    main()

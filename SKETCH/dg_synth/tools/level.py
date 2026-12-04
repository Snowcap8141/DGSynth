#!/usr/bin/env python3
# level.py - pareggia il volume dei preset: suona ognuno con il motore vero, misura il picco RMS e corregge il guadagno del mixer.
import subprocess, json, os, sys
import presets_def as D
USER = 5                                        # i primi 5 slot della tabella sono i preset dell'utente: non si livellano

def run(src):
    subprocess.check_call(["python3", "gen_factory.py", src, "pv_factory.h", "gains.json"], stdout=subprocess.DEVNULL)
    subprocess.check_call(["g++", "-std=c++17", "-O2", "-Wno-unused-function", "-I.", "factory_check.cpp", "-o", "factory_check"])
    args = []
    for k, (name, cat, kw) in enumerate(D.PRESETS):
        notes = kw.get("notes", D.CAT[cat][0])
        if kw.get("voices", "mono") != "poly": notes = notes[:1]            # in MONO e UNISON si suona una nota sola
        args.append("%d:%s" % (k + USER, ",".join(str(n) for n in notes)))
    out = subprocess.check_output(["./factory_check"] + args).decode().strip().split("\n")
    rows = []
    for l in out:
        f = l.split(",")
        if int(f[0]) < USER: continue
        rows.append(dict(k=int(f[0]) - USER, name=f[1], pk=float(f[2]), peak=float(f[3]), tpk=float(f[4]), t90=float(f[5]), r12=float(f[6]), r27=float(f[7]), bad=int(f[8])))
    return rows

def main(src, iters=6):
    gains = json.load(open("gains.json")) if os.path.exists("gains.json") else {}
    for it in range(iters):
        json.dump(gains, open("gains.json", "w"))
        rows = run(src)
        worst = 0
        for r, (name, cat, kw) in zip(rows, D.PRESETS):
            tgt = kw.get("tgt", D.CAT[cat][1])
            g = gains.get(name, 1.0)
            ratio = tgt / max(r["pk"], 1e-4)
            worst = max(worst, abs(1 - ratio))
            gains[name] = max(0.05, min(6.0, g * ratio ** 0.85))
        print("giro %d: scostamento massimo dall'obiettivo %.0f%%" % (it, worst * 100))
    json.dump(gains, open("gains.json", "w"))
    rows = run(src)
    json.dump(rows, open("measures.json", "w"))
    return rows

if __name__ == "__main__":
    main(sys.argv[1])

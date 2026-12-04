# build_defs.py - costruisce presets_def.py (i 94 preset di fabbrica, slot 6..99) per il filtro MOOG: parte dal timbro dei preset precedenti
# (cutoff riportato al Moog con il fattore trovato da moog_fit) e vi applica scelte di carattere "Moog": risonanza, inviluppo, tracking, effetti.
import csv, re, math
import presets_def_old as O
fit = {r[1]: (float(r[3]), float(r[4])) for r in csv.reader(open('fit.csv'))}
old = {n: (c, dict(O.BASE, **kw)) for (n, c, kw) in O.PRESETS}
order = [n for (n, c, kw) in O.PRESETS]

def r3(x):                       # 3 cifre significative
    return float("%.3g" % x)

OVR = {}                         # nome -> modifiche (dopo il cutoff riportato al Moog)
REN = {}                         # nome vecchio -> (nuovo nome, categoria, definizione completa)
def o(name, **kw): OVR[name] = kw

# ---------------- BASSI ----------------
o("Sub Bass", res=.10, fenv=1.5, kbd=.3, cut=900)
o("Moog Bass", res=.45, fenv=3.6, kbd=.4, cut=800, fd=.2)
o("Acid Bass", res=.80, fenv=4.5, kbd=.5, cut=480, fd=.2, glide=.07)
o("Fat Unison Bass", res=.35, fenv=3.5, cut=1000, cho=(.4, .6, .35))
o("PWM Bass", res=.25, fenv=2.5, cut=1300, kbd=.3)
o("Wobble Bass", res=.60, flfo=3.0, lfor=4.67, cut=700, kbd=.3)
o("Reese Bass", res=.12, cut=1700, flg=(.15, .5, .3, .25))
o("Synth Bass 1", res=.45, fenv=3.8, cut=1000, kbd=.4)
o("Rubber Bass", res=.60, fenv=5.0, cut=520, fd=.09, kbd=.3)
o("Fretless Bass", res=.15, fenv=2.0, cut=2200, kbd=.5)
# sostituiti da suoni che usano le novita'
REN["Square Bass"] = ("Moog Sine Bass", 'BASS', dict(o1r=2, o1w=0, m1=.15, mn=.005, cut=261.63, res=.985, kbd=1.0, fenv=0, flfo=0, aa=.004, ad=.6, as_=.75, ar=.3, glide=.03, voices='mono'))
REN["Dirty Bass"] = ("S&H Bass", 'BASS', dict(o1r=1, o2r=1, o2w=2, o2t=-.05, m1=.8, m2=.5, mn=.05, cut=600, res=.5, fenv=2.5, fa=.001, fd=.25, fs=.3, fr=.2, flfo=2.0, lfow=1, lfor=4.67, kbd=.4, aa=.002, ad=.3, as_=.85, ar=.12, voices='mono'))

# ---------------- LEAD ----------------
o("Saw Lead", res=.30, fenv=1.8, kbd=.6, cut=5200)
o("Square Lead", res=.25, fenv=2.0, kbd=.6, cut=6500)
o("Sync Lead", res=.20, cut=16000, kbd=.4)
o("Fat Unison Lead", res=.30, fenv=2.0, cut=5500)
o("PWM Lead", res=.25, cut=6000)
o("Soft Lead", res=.15, cut=4200)
o("Screamer", res=.70, fenv=2.5, kbd=.8, cut=2600)
o("Whistle Lead", res=.10, cut=9000)
o("Trance Lead", res=.35, fenv=2.5, cut=7500)
o("Poly Lead", res=.30, kbd=.7, cut=4800)
o("Glide Lead", res=.40, kbd=.6, cut=4200)
REN["Detune Duo"] = ("Moog Whistle", 'LEAD', dict(o1r=2, o1w=0, m1=.2, mn=.01, cut=261.63, res=.99, kbd=1.0, fenv=0, flfo=.08, lfow=0, lfor=5.5, glide=.12,
                       aa=.08, ad=.3, as_=1, ar=.3, voices='mono', rev=(.4, .5, .2), echo=(.3, .3, 4500, .2, 0)))

# ---------------- PAD ----------------
o("Warm Pad", res=.15, cut=2600)
o("Glass Pad", res=.30, cut=7000)
o("PWM Pad", res=.12, cut=4000)
o("Dark Pad", res=.20, fenv=1.5, cut=1300)
o("Evolving Pad", res=.35, flfo=1.6, lfor=.12, cut=3400, flg=(.12, .5, .3, .2))
o("Space Pad", res=.25, cut=4500)
o("Sweep Pad", res=.45, fenv=3.5, cut=900)
o("Soft Pad", res=.05, cut=3300)
o("Bright Pad", res=.12, cut=6500)
o("Ambient Pad", res=.20, flfo=.8, lfor=.08, cut=2800)
o("Analog Pad", res=.20, cut=3600)
REN["Motion Pad"] = ("S&H Pad", 'PAD', dict(voices='poly', o1w=2, o2w=1, pw=.5, pwm=.4, lfor=1.4, lfow=1, m1=.7, m2=.5, cut=2200, res=.35, flfo=1.6, fa=.4, fd=1, fs=.8,
                     aa=.8, ad=1, as_=.85, ar=2.0, kbd=.4, cho=(.5, .6, .35), rev=(.55, .5, .25)))

# ---------------- ARCHI / OTTONI ----------------
for n, c in [("Strings 1", 4000), ("Strings 2 Slow", 3600), ("Solina", 4500), ("Violins", 5800), ("Cellos", 2400), ("Pizzicato", 4500), ("Tremolo Strings", 4200), ("Orchestra", 4000)]:
    o(n, cut=c, res=.08)
o("Pizzicato", res=.25, fenv=2.5)
o("Brass 1", res=.20, fenv=3.2, cut=1500)
o("Synth Brass 2", res=.30, fenv=3.4, cut=1600)
o("Trumpet", res=.35, fenv=2.6, cut=2600, kbd=.7)
o("Sax", res=.40, fenv=1.8, cut=3000, kbd=.7)
o("French Horns", res=.15, fenv=2.0, cut=1200)
o("Flute", res=.12, cut=4200)

# ---------------- TASTIERE ----------------
o("E.Piano 1", res=.12, cut=3700)
o("Rhodes", res=.10, cut=3000)
o("Piano", res=.05, cut=6000)
o("Clavinet", res=.50, fenv=3.0, cut=1500, kbd=.8, fd=.12, fmode=1)
o("Organ 1", res=.0, cut=12000)
o("Organ 2 Rock", res=.20, cut=7000)
o("Harpsichord", res=.20, fenv=2.0, cut=7500)
o("Wurly", res=.20, cut=4000)
o("Accordion", res=.10, cut=4500)
o("Harmonica", res=.45, cut=1700, kbd=.7, fmode=1, o1w=2, pw=.3, o2w=1, m1=.7, m2=.4, mn=.05, fenv=1.2, fa=.03, fd=.3, fs=.7)

# ---------------- PLUCK ----------------
o("Pluck 1", res=.60, fenv=4.5, cut=500, fd=.22, kbd=.5, cho=(.6, .6, .3), flg=(.2, .5, .3, .2))
o("Harp", res=.10, cut=6000)
o("Marimba", res=.30, fenv=3.0, cut=2500)
o("Vibes", res=.05, cut=6000)
o("Kalimba", res=.20, fenv=2.0, cut=4800)
o("Glass Bell", res=.05, cut=11000)
o("Xylophone", res=.30, fenv=2.6, cut=7000)
o("Music Box", res=.05, cut=7500)
o("Bell Tower", res=.05, cut=9000)
o("Steel Drum", res=.25, cut=3600)

# ---------------- VOCI (prima passa-banda: ora passa-basso risonante, come le vocali di un Moog) ----------------
o("Choir Ah", res=.55, cut=850, flfo=.3, lfor=4.0, kbd=.6, fmode=1)
o("Vox Humana", res=.60, cut=1300, kbd=.7, fmode=1, o1w=2, pw=.4, o2w=1, m1=.7, m2=.5)
o("Ooh Voice", res=.20, cut=2000)
o("Male Choir", res=.50, cut=550, kbd=.5, fmode=1)
o("Space Voices", res=.55, cut=1200, flfo=1.4, lfor=.25, fmode=1, kbd=.5)
o("Robot Voice", res=.70, cut=900, flfo=1.4, lfow=1, lfor=6.0, fmode=1, kbd=.5)

# ---------------- RITMICI: sequenze vere ----------------
def S(*notes): return list(notes)
REN["Pulse Gater"] = ("Pulse Gater", 'RHYTHM', dict(voices='poly', o2t=.1, m1=.7, m2=.7, cut=3000, res=.30, fenv=2.5, fa=.001, fd=.18, fs=.2, fr=.2, aa=.002, ad=.2, as_=.5, ar=.15, kbd=.5,
    echo=(.31, .4, 5000, .3, 1), bpm=128, steps=S('C3', None, None, 'C3', None, None, 'D#3', None, 'G3', None, None, 'G3', None, None, 'A#3', None)))
REN["Throbber"] = ("Throbber", 'RHYTHM', dict(o1r=1, o2r=1, o2t=.1, m1=.8, m2=.6, cut=900, res=.45, fenv=3.0, fa=.001, fd=.14, fs=.35, fr=.12, aa=.002, ad=.2, as_=.9, ar=.1, kbd=.4, bpm=124,
    steps=S('C2', None, 'C2', 'C2', None, 'C2', None, 'C2', 'C2', None, 'C2', 'C2', None, 'C2', None, 'D#2'), notes=[36]))
REN["Echo Pluck Seq"] = ("Echo Pluck Seq", 'RHYTHM', dict(voices='poly', m1=.9, cut=600, res=.60, fenv=4.5, fa=.001, fd=.2, fs=0, fr=.15, aa=.001, ad=.25, as_=0, ar=.15, kbd=.6,
    echo=(.375, .55, 5000, .5, 1), rev=(.4, .5, .2), cho=(.5, .5, .25), bpm=120,
    steps=S('C4', 'D#4', 'G4', 'A#4', 'C5', 'A#4', 'G4', 'D#4', 'C4', None, 'G3', None, 'A#3', None, 'C4', None)))
REN["Rhythmic Pad"] = ("Acid Seq", 'RHYTHM', dict(o1r=1, m1=.9, cut=420, res=.82, fenv=4.5, fa=.001, fd=.2, fs=0, fr=.1, aa=.002, ad=.25, as_=.8, ar=.08, glide=.06, kbd=.6, voices='mono',
    echo=(.34, .35, 4000, .25, 0), bpm=132, steps=S('C3', 'C3', 'C4', None, 'C3', 'D#3', None, 'C3', 'G3', None, 'C3', 'C4', 'A#3', None, 'G3', 'C3'), notes=[36]))
REN["Arp Bell Echo"] = ("Arp Bell Echo", 'RHYTHM', dict(voices='poly', o1r=3, o1w=0, o2r=3, o2w=0, o2t=7, m1=.9, m2=.3, cut=8000, res=.05, aa=.001, ad=.5, as_=0, ar=.3, kbd=.8,
    echo=(.3, .6, 6000, .5, 1), rev=(.6, .4, .3), bpm=100, steps=S('C5', None, 'G4', None, 'D#5', None, 'G4', 'C5', None, 'A#4', None, 'G4', 'D#5', None, 'C5', None)))

# ---------------- PERCUSSIONI: il filtro che auto-oscilla, spazzato dall'inviluppo, fa il "boom" (come un kick analogico) ----------------
def ev(*i): return [('C2' if k in i else None) for k in range(16)]
REN["Kick"] = ("Kick", 'PERC', dict(o1r=2, o1w=0, m1=0, mn=.35, cut=45, res=1.0, fenv=3.3, fa=.001, fd=.085, fs=0, fr=.05, kbd=0, aa=.001, ad=.32, as_=0, ar=.08, voices='mono',
    bpm=128, steps=ev(0, 4, 8, 12), notes=[36]))
REN["Snare"] = ("Snare", 'PERC', dict(o1r=2, o1w=0, m1=.35, mn=.9, cut=3800, res=.30, fenv=1.6, fa=.001, fd=.07, fs=0, fr=.08, kbd=0, aa=.001, ad=.16, as_=0, ar=.08, voices='mono',
    rev=(.25, .7, .15), bpm=128, steps=[None] * 4 + ['C3'] + [None] * 7 + ['C3'] + [None] * 3, notes=[48]))
REN["Hi-Hat"] = ("Hi-Hat", 'PERC', dict(o1r=3, o1w=2, o2r=3, o2w=2, o2t=6.5, xmod=.6, m1=.25, m2=.25, mn=.8, cut=16000, res=.10, kbd=0, aa=.001, ad=.045, as_=0, ar=.03, voices='mono',
    bpm=128, steps=['C5'] * 16, notes=[72]))
REN["Open Hat"] = ("Open Hat", 'PERC', dict(o1r=3, o1w=2, o2r=3, o2w=2, o2t=6.5, xmod=.6, m1=.25, m2=.25, mn=.8, cut=15000, res=.10, kbd=0, aa=.001, ad=.32, as_=0, ar=.2, voices='mono',
    bpm=128, steps=[None, None, 'C5', None] * 4, notes=[72]))
REN["Tom"] = ("Tom", 'PERC', dict(voices='poly', o1r=2, o1w=0, m1=.10, mn=.01, cut=261.63, res=.98, fenv=2.2, fa=.001, fd=.12, fs=0, fr=.1, kbd=1.0, aa=.001, ad=.4, as_=0, ar=.1,
    rev=(.3, .6, .12), bpm=120, steps=[None] * 12 + ['G3', 'E3', 'D3', 'C3'], notes=[48]))
REN["Clap"] = ("Clap", 'PERC', dict(o1r=2, m1=0, mn=.9, cut=3200, res=.30, fenv=1.0, fa=.001, fd=.05, fs=0, fr=.05, kbd=0, aa=.001, ad=.09, as_=0, ar=.1, voices='mono',
    echo=(.03, .4, 5000, .45, 0), rev=(.3, .6, .25), bpm=128, steps=[None] * 4 + ['C4'] + [None] * 7 + ['C4'] + [None] * 3, notes=[60]))

# ---------------- EFFETTI ----------------
o("Laser", res=.50, cut=8000, fenv=0)
REN["Wind"] = ("Wind", 'FX', dict(m1=0, mn=.9, cut=500, res=.55, flfo=2.5, lfor=.12, lfow=0, aa=1.8, ad=1, as_=1, ar=2.5, kbd=0, rev=(.7, .5, .4), voices='mono', notes=[48]))
o("Riser", res=.80, fenv=5.0, cut=300, fa=5.0)
o("Engine", res=.30, cut=1300)
o("Siren", res=.15, cut=7000)
REN["Alien Texture"] = ("S&H Computer", 'FX', dict(o1w=0, o2w=2, o2t=7, m1=.7, m2=.5, xmod=.5, vib=7.0, lfow=1, lfor=8.0, cut=1800, res=.7, flfo=2.0, kbd=.3, aa=.01, ad=.4, as_=1, ar=.6,
    echo=(.19, .55, 4000, .4, 1), rev=(.6, .5, .3), voices='mono', notes=[48]))
o("Thunder", res=.30, cut=1100, fenv=2.5)

# ---------------- costruzione ----------------
NOTES = {'C': 0, 'C#': 1, 'D': 2, 'D#': 3, 'E': 4, 'F': 5, 'F#': 6, 'G': 7, 'G#': 8, 'A': 9, 'A#': 10, 'B': 11}
out = []
for name in order:
    cat, b = old[name]
    x, fr = fit[name]
    kw = {k: v for k, v in O.PRESETS[order.index(name)][2].items()}
    if name in REN:
        nn, ncat, full = REN[name]
        nm, c2, kw2 = nn, ncat, dict(full)
    else:
        nm, c2 = name, cat
        kw2 = dict(kw)
        if kw.get('fmode') == 2: kw2['fmode'] = 1
        kw2.pop('fmode', None) if kw2.get('fmode') == 1 and name not in OVR else None
        cut_new = r3(min(18000, b['cut'] * x))
        kw2['cut'] = cut_new
        kw2['res'] = r3(min(.25, max(fr, b['res'] * .6))) if b['res'] < .5 else .55
        # la lfow e' cambiata: 1 (su) -> 2, 2 (giu') -> 3 e' gia' stato fatto nelle vecchie definizioni
        kw2.update(OVR.get(name, {}))
    # la tabella dei livelli segue la categoria e le note di prova
    out.append((nm, c2, kw2))
# ordine: stesso degli slot 6..99
open('new_defs.json', 'w').write(__import__('json').dumps(out))
print(len(out), "preset")

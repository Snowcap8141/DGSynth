# presets_p5.py - i preset di fabbrica del modello PROPHET-5 (SETTINGS -> SYNTH MODEL), slot 1..32 della sua memoria.
# Stesse chiavi di presets_def.py (valori fisici), piu' due del Prophet-5:
#   sync = 1 -> OSC A SYNC (l'oscillatore A riparte con il B), pmf = POLY-MOD FIL ENV in semitoni (l'inviluppo del filtro alza l'oscillatore A).
# Il modello PROPHET-5 non ha sub-oscillatore, ne' tremolo, e l'amplificatore segue sempre il suo inviluppo: ms, sub, aenv, atrem qui non servono.
# Forme d'onda: o1w (A: 1 dente di sega, 2 quadra; l'oscillatore A non ha il triangolo) e o2w (B: 0 triangolo, 1 dente di sega, 2 quadra) diventano i tasti SHAPE;
# vib / flfo / pwm / lfow diventano LFO e WHEEL-MOD (vedi gen_factory_p5.py). Oppure i tasti a mano: asaw asqr bsaw btri bsqr pwb blo bkbd pfa ppa pfl
# lsaw ltri lsqr lamt wmix wfa wfb wpa wpb wfl rel vint (0/1 per i tasti, 0..1 per le manopole).
# Nomi al massimo 16 caratteri. Rigenerare con:  python gen_factory_p5.py .. ../pv_factory_p5.h gains_p5.json
PRESETS = []
def M(name, cat, **kw):
    assert len(name) <= 16, name
    PRESETS.append((name, cat, kw))

POLY = dict(voices='poly')
# ---- ottoni e archi: il suono per cui il Prophet-5 e' famoso ----
M('Prophet Brass', 'BRASS', **POLY, o2t=0.07, m1=0.8, m2=0.8, cut=650, res=0.15, fenv=3.0, fa=0.06, fd=0.5, fs=0.55, fr=0.3, aa=0.03, ad=0.4, as_=0.9, ar=0.3, kbd=0.5, rev=(0.35, 0.5, 0.15))
M('Fifth Brass', 'BRASS', **POLY, o2t=7.03, m1=0.8, m2=0.6, cut=700, res=0.2, fenv=2.8, fa=0.05, fd=0.6, fs=0.5, fr=0.3, aa=0.02, ad=0.4, as_=0.9, ar=0.25, kbd=0.5)
M('Poly Strings', 'STR', **POLY, o2t=0.1, m1=0.8, m2=0.8, cut=2400, res=0.1, fenv=0.8, fa=0.4, fd=1.0, fs=0.8, fr=0.8, aa=0.45, ad=1.0, as_=0.9, ar=1.2, pwm=0.0, kbd=0.4, rev=(0.6, 0.4, 0.3))
M('Big Pad', 'PAD', **POLY, o1w=2, o2w=2, o2t=-0.08, pw=0.5, pwm=0.4, lfor=0.5, m1=0.8, m2=0.8, cut=1500, res=0.15, fenv=1.0, fa=1.0, fd=2.0, fs=0.7, fr=1.5, aa=1.2, ad=1.5, as_=0.9, ar=1.8, kbd=0.3, rev=(0.8, 0.4, 0.35))
M('Sweep Pad', 'PAD', **POLY, o2t=0.12, m1=0.8, m2=0.8, cut=380, res=0.6, fenv=2.6, fa=2.5, fd=3.0, fs=0.5, fr=2.0, aa=1.4, ad=2.0, as_=0.9, ar=2.0, kbd=0.3, rev=(0.8, 0.4, 0.35))
M('Choir', 'VOICE', **POLY, o1w=2, pw=0.45, pwm=0.3, lfor=4.5, o2t=0.08, m1=0.7, m2=0.7, cut=1200, res=0.55, fenv=0.6, fa=0.5, fd=1.0, fs=0.8, fr=1.0, aa=0.6, ad=1.0, as_=0.9, ar=1.0, vib=0.08, kbd=0.6, rev=(0.7, 0.5, 0.35))
M('Detuned Saws', 'PAD', **POLY, o2t=0.15, m1=0.8, m2=0.8, cut=6000, res=0.1, fenv=0.5, fa=0.01, fd=0.8, fs=0.8, fr=0.5, aa=0.01, ad=0.5, as_=0.9, ar=0.5, kbd=0.3, cho=(0.5, 0.5, 0.3))
# ---- sync e poly-mod: i suoni "graffiati" ----
M('Sync Lead', 'LEAD', sync=1, pmf=24, o2t=0, m1=0.9, m2=0.0, cut=6000, res=0.2, fenv=1.0, fa=0.001, fd=0.6, fs=0.2, fr=0.3, aa=0.003, ad=0.3, as_=0.9, ar=0.25, glide=0.03, kbd=0.5, echo=(0.33, 0.3, 5000, 0.2, 0))
M('Sync Sweep', 'LEAD', **POLY, sync=1, pmf=36, m1=0.9, m2=0.0, cut=5000, res=0.15, fenv=0.8, fa=0.6, fd=2.0, fs=0.3, fr=1.0, aa=0.01, ad=0.5, as_=0.9, ar=0.8, kbd=0.4, rev=(0.5, 0.5, 0.2))
M('Sync Comp', 'KEYS', **POLY, sync=1, pmf=18, m1=0.9, m2=0.2, cut=4000, res=0.2, fenv=1.2, fa=0.001, fd=0.3, fs=0.2, fr=0.2, aa=0.002, ad=0.4, as_=0.7, ar=0.2, kbd=0.5)
M('Sync Bass', 'BASS', sync=1, pmf=12, o1r=2, o2r=1, m1=0.9, m2=0.0, cut=1500, res=0.3, fenv=2.0, fa=0.001, fd=0.2, fs=0.2, fr=0.1, aa=0.002, ad=0.3, as_=0.85, ar=0.1, kbd=0.4)
M('Poly-Mod Bell', 'BELL', **POLY, o2r=3, o2w=0, xmod=0.6, m1=0.9, m2=0.0, cut=9000, res=0.05, fenv=0.0, aa=0.001, ad=1.5, as_=0.0, ar=1.5, kbd=0.2, rev=(0.6, 0.4, 0.3))
M('Ambient Bell', 'BELL', **POLY, o2r=3, o2w=0, o2t=0.05, xmod=0.35, m1=0.9, m2=0.1, cut=6000, res=0.1, fenv=0.5, fa=0.001, fd=2.0, fs=0.3, fr=2.0, aa=0.002, ad=2.5, as_=0.2, ar=2.5, rev=(0.9, 0.3, 0.4), echo=(0.45, 0.45, 3500, 0.25, 1))
M('Metal Clang', 'FX', **POLY, o2r=3, o2t=5.3, xmod=0.9, m1=0.9, cut=7000, res=0.2, fenv=1.0, fa=0.001, fd=0.3, fs=0.0, fr=0.3, aa=0.001, ad=0.6, as_=0.0, ar=0.5)
M('Poly-Mod Growl', 'LEAD', o2r=1, o2w=2, xmod=0.45, pmf=6, m1=0.9, cut=1800, res=0.4, fenv=2.0, fa=0.01, fd=0.5, fs=0.5, fr=0.3, aa=0.005, ad=0.3, as_=0.9, ar=0.25, glide=0.04, kbd=0.5)
# ---- bassi ----
M('Funk Bass', 'BASS', o1r=1, o2r=1, o2w=2, m1=0.8, m2=0.6, cut=400, res=0.5, fenv=3.5, fa=0.001, fd=0.18, fs=0.0, fr=0.1, aa=0.001, ad=0.3, as_=0.8, ar=0.08, kbd=0.4)
M('Hard Bass', 'BASS', o1r=1, o2r=0, o2t=0.05, m1=0.8, m2=0.7, cut=600, res=0.3, fenv=3.0, fa=0.001, fd=0.25, fs=0.2, fr=0.12, aa=0.002, ad=0.4, as_=0.9, ar=0.1, kbd=0.3)
M('Round Bass', 'BASS', o1r=1, o2r=1, o2w=0, o2t=0.04, m1=0.5, m2=0.9, cut=900, res=0.2, fenv=1.5, fa=0.002, fd=0.4, fs=0.4, fr=0.2, aa=0.003, ad=0.5, as_=0.9, ar=0.15, glide=0.02, kbd=0.3)
# ---- lead ----
M('Lead 5', 'LEAD', o1w=1, o2w=2, o2t=0.09, m1=0.8, m2=0.6, cut=3500, res=0.35, fenv=1.5, fa=0.005, fd=0.5, fs=0.6, fr=0.3, aa=0.004, ad=0.3, as_=0.9, ar=0.3, glide=0.06, vib=0.1, lfor=5.5, kbd=0.6, echo=(0.33, 0.3, 5000, 0.2, 0))
M('Unison Lead', 'LEAD', voices='unison', o2t=7.0, m1=0.8, m2=0.6, cut=4000, res=0.25, fenv=1.2, fd=0.5, fs=0.7, aa=0.004, ad=0.3, as_=0.9, ar=0.3, glide=0.05, kbd=0.5, rev=(0.4, 0.5, 0.2))
M('Soft Flute', 'LEAD', o2w=0, m1=0.0, m2=0.9, mn=0.05, cut=2500, res=0.1, fenv=0.6, fa=0.08, fd=0.5, fs=0.8, fr=0.3, aa=0.08, ad=0.3, as_=1.0, ar=0.3, vib=0.12, lfor=5.0, kbd=0.5, rev=(0.5, 0.5, 0.25))
# ---- tastiere e pizzicati ----
M('Clav', 'KEYS', **POLY, o1w=2, pw=0.2, m1=0.9, m2=0.0, cut=1800, res=0.3, fenv=2.5, fa=0.001, fd=0.15, fs=0.0, fr=0.1, aa=0.001, ad=0.3, as_=0.0, ar=0.1, kbd=0.7)
M('Electric Piano', 'KEYS', **POLY, o1w=2, o1r=3, pw=0.3, o2w=0, m1=0.25, m2=0.9, cut=2000, res=0.1, fenv=1.5, fa=0.001, fd=0.6, fs=0.2, fr=0.4, aa=0.001, ad=1.2, as_=0.3, ar=0.5, kbd=0.5, cho=(0.8, 0.4, 0.3))
M('Organ', 'KEYS', **POLY, o1w=2, o2w=2, o2r=3, pw=0.5, m1=0.8, m2=0.6, cut=5000, res=0.05, fenv=0.0, aa=0.005, ad=0.1, as_=1.0, ar=0.05, kbd=0.3, rev=(0.4, 0.5, 0.15))
M('Harpsichord', 'KEYS', **POLY, o1w=2, pw=0.15, o2r=3, m1=0.8, m2=0.5, cut=4000, res=0.1, fenv=1.5, fa=0.001, fd=0.4, fs=0.0, fr=0.3, aa=0.001, ad=0.8, as_=0.0, ar=0.4, kbd=0.5)
M('Pluck', 'PLUCK', **POLY, m1=0.9, m2=0.0, cut=900, res=0.4, fenv=3.5, fa=0.001, fd=0.2, fs=0.0, fr=0.2, aa=0.001, ad=0.5, as_=0.0, ar=0.3, kbd=0.5, echo=(0.3, 0.35, 4500, 0.25, 1))
M('Koto', 'PLUCK', **POLY, o1w=2, pw=0.1, xmod=0.2, o2r=3, m1=0.9, cut=3000, res=0.2, fenv=1.5, fa=0.001, fd=0.25, fs=0.0, fr=0.2, aa=0.001, ad=0.6, as_=0.0, ar=0.4, kbd=0.5, rev=(0.5, 0.5, 0.2))
# ---- effetti e percussioni ----
M('Laser', 'FX', pmf=48, o1w=1, m1=0.9, cut=8000, res=0.3, fenv=0.0, fa=0.001, fd=0.3, fs=0.0, fr=0.2, aa=0.001, ad=0.35, as_=0.0, ar=0.2)
M('Sci-Fi S&H', 'FX', **POLY, lfow=1, lfor=8, flfo=2.5, m1=0.8, m2=0.6, o2t=0.1, cut=1200, res=0.7, fenv=0.5, fa=0.01, fd=0.5, fs=0.7, fr=0.5, aa=0.01, ad=0.5, as_=0.9, ar=0.6, echo=(0.375, 0.5, 4000, 0.3, 1))
M('Noise Wind', 'FX', m1=0.0, m2=0.0, mn=1.0, cut=1500, res=0.8, flfo=1.5, lfor=0.2, fenv=0.0, aa=1.5, ad=1.0, as_=1.0, ar=2.0, rev=(0.8, 0.4, 0.3))
M('Tom', 'PERC', **POLY, pmf=24, m1=0.9, cut=700, fenv=0.0, fa=0.001, fd=0.15, fs=0.0, fr=0.15, aa=0.001, ad=0.3, as_=0.0, ar=0.25)
M('INIT P5', 'LEAD', **POLY, m1=0.8, m2=0.0, cut=3000, res=0.1, fenv=0.0)

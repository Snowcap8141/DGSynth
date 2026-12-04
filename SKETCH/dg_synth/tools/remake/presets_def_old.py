# presets_def.py - i 94 preset di fabbrica (slot 6..99), scritti in unita' fisiche.
# Chiavi: o1r/o2r = ottava (0=32', 1=16', 2=8', 3=4'), o1w/o2w = forma (0 tri, 1 saw, 2 pulse), o2t = intonazione osc2 in semitoni,
# tune = cent, pw = larghezza impulso (0..1), pwm = profondita' PWM, sub = 0 off, 1 -1, 2 -2, 3 -2 pulse, glide in s, vib = semitoni di vibrato,
# xmod = cross-mod, lfow = 0 tri/1 S/H/2 rampa su/3 rampa giu', lfor = Hz, cut = Hz, res, fmode = 1 MOOG (il filtro unico, 24 dB a scala; 0 suona uguale)/2 BP (solo per i preset che lo usavano), fenv/flfo = ottave, kbd = tracking,
# fa/fd/fs/fr = inviluppo filtro (s, s, livello, s), aa/ad/as_/ar = inviluppo AMP, aenv = quantita' inviluppo AMP, atrem = tremolo,
# m1/m2/ms/mn = livelli del mixer (osc1, osc2, sub, rumore), voices = mono / unison / poly,
# rev=(size,damp,mix) echo=(tempo s, feedback, tono Hz, mix, ping-pong) flg=(rate Hz, depth, feedback, mix) cho=(rate Hz, depth, mix).
BASE = dict(o1r=2, o1w=1, o2r=2, o2w=1, o2t=0, tune=0, pw=.5, pwm=0, sub=0, glide=0, vib=0, xmod=0, lfow=0, lfor=5,
            cut=3000, res=.1, fmode=1, fenv=0, flfo=0, kbd=0, fa=.005, fd=.4, fs=.7, fr=.3,
            aa=.005, ad=.4, as_=.7, ar=.3, aenv=1, atrem=0, m1=.8, m2=0, ms=0, mn=0, voices='mono')

CAT = {'BASS': ([36], .18), 'LEAD': ([60], .18), 'PAD': ([48, 55, 64], .18), 'STR': ([48, 55, 64], .18), 'BRASS': ([48, 55, 60], .18),
       'KEYS': ([48, 55, 64], .18), 'PLUCK': ([60, 67], .18), 'VOICE': ([48, 55, 64], .16), 'RHYTHM': ([48, 55], .18),
       'PERC': ([48], .12), 'FX': ([48], .14)}
PRESETS = []
def M(name, cat, **kw):
    PRESETS.append((name, cat, kw))

# ======================= BASSI (6-17) =======================
M("Sub Bass", 'BASS', o1r=1, o1w=0, m1=.9, sub=1, ms=.7, cut=500, res=.05, fenv=1.0, fa=.001, fd=.25, fs=.3, fr=.2, aa=.003, ad=.4, as_=.9, ar=.12)
M("Moog Bass", 'BASS', o1r=1, o2r=1, o2t=.08, m1=.8, m2=.7, sub=1, ms=.4, cut=380, res=.35, fenv=3.2, fa=.001, fd=.22, fs=.18, fr=.15,
  aa=.002, ad=.5, as_=.85, ar=.14, glide=.02, kbd=.4)
M("Acid Bass", 'BASS', o1r=1, m1=.9, cut=260, res=.85, fenv=4.2, fa=.001, fd=.19, fs=0, fr=.1, aa=.002, ad=.3, as_=1, ar=.06, glide=.07,
  echo=(.28, .35, 4000, .25, 0))
M("Square Bass", 'BASS', o1r=1, o1w=2, pw=.5, m1=.9, sub=1, ms=.3, cut=700, res=.15, fenv=2.2, fd=.3, fs=.3, fr=.15, aa=.003, ad=.3, as_=.9, ar=.12)
M("Fat Unison Bass", 'BASS', voices='unison', o1r=1, o2r=1, o2t=.12, m1=.7, m2=.7, cut=550, res=.2, fenv=2.5, fa=.001, fd=.25, fs=.3, fr=.2,
  aa=.004, ad=.3, as_=.9, ar=.15)
M("PWM Bass", 'BASS', o1r=1, o1w=2, pw=.5, pwm=.6, lfor=1.6, m1=.9, cut=800, res=.1, fenv=1.8, fd=.35, fs=.4, fr=.2, aa=.003, ad=.3, as_=.9, ar=.12)
M("Wobble Bass", 'BASS', o1r=1, o2r=1, o2t=-.1, m1=.8, m2=.6, cut=320, res=.55, flfo=2.6, lfor=3.2, aa=.003, ad=.2, as_=1, ar=.1)
M("Reese Bass", 'BASS', o1r=1, o2r=1, o2t=.18, m1=.8, m2=.8, cut=900, res=.1, fa=.01, fd=.5, fs=1, fr=.3, aa=.01, ad=.5, as_=1, ar=.3,
  cho=(.4, .6, .5))
M("Synth Bass 1", 'BASS', o1r=1, o2r=2, o2w=2, m1=.9, m2=.35, cut=600, res=.3, fenv=3.0, fa=.001, fd=.15, fs=.25, fr=.15, aa=.002, ad=.4, as_=.8, ar=.12, kbd=.3)
M("Rubber Bass", 'BASS', o1r=1, o2r=1, o2w=0, m1=.9, m2=.5, cut=250, res=.55, fenv=4.5, fa=.001, fd=.09, fs=0, fr=.08,
  aa=.001, ad=.25, as_=.15, ar=.1, glide=.01)
M("Fretless Bass", 'BASS', o1r=1, o1w=0, o2r=2, m1=.9, m2=.25, cut=1200, res=.1, fenv=1.5, fa=.003, fd=.6, fs=.5, fr=.25,
  aa=.004, ad=.8, as_=.6, ar=.3, glide=.05, kbd=.5)
M("Dirty Bass", 'BASS', o1r=1, o2r=1, o2w=2, o2t=-.05, m1=.8, m2=.5, mn=.06, xmod=.25, cut=900, res=.35, fenv=2.5, fa=.001, fd=.2, fs=.2, fr=.15,
  aa=.002, ad=.3, as_=.8, ar=.1)

# ======================= LEAD (18-29) =======================
M("Saw Lead", 'LEAD', o2t=.1, m1=.8, m2=.7, cut=3500, res=.2, fenv=1.2, fa=.005, fd=.4, fs=.6, fr=.3, aa=.005, ad=.3, as_=.9, ar=.25, kbd=.5, glide=.04,
  echo=(.33, .3, 5000, .2, 0), rev=(.3, .5, .15))
M("Square Lead", 'LEAD', o1w=2, o2w=2, o2t=.12, pw=.5, m1=.8, m2=.6, cut=4500, res=.15, fenv=1.5, fd=.3, fs=.6, aa=.005, ad=.3, as_=.9, ar=.2,
  glide=.03, kbd=.5, echo=(.3, .3, 5000, .2, 0))
M("Sync Lead", 'LEAD', o2t=7, m1=.8, m2=.7, xmod=.55, cut=6000, res=.2, fenv=1.0, fd=.4, fs=.7, aa=.004, ad=.3, as_=.9, ar=.2, kbd=.6, glide=.05)
M("Fat Unison Lead", 'LEAD', voices='unison', o2t=.12, m1=.8, m2=.7, cut=4500, res=.25, fenv=1.5, fd=.4, fs=.7, aa=.004, ad=.3, as_=.9, ar=.3,
  kbd=.5, cho=(.8, .5, .35), rev=(.4, .5, .2))
M("PWM Lead", 'LEAD', o1w=2, o2w=2, o2t=.1, pw=.5, pwm=.55, lfor=2.4, m1=.8, m2=.6, cut=4000, res=.15, fenv=1.2, fd=.4, fs=.7, aa=.005, ad=.3, as_=.9, ar=.25,
  glide=.04, kbd=.5, cho=(.7, .5, .3))
M("Soft Lead", 'LEAD', o1w=0, m1=.9, m2=.3, cut=2800, res=.1, fenv=.8, fd=.5, fs=.7, aa=.02, ad=.3, as_=.9, ar=.35, glide=.1, vib=.12, lfor=5.2, kbd=.4,
  rev=(.45, .5, .25))
M("Screamer", 'LEAD', o2w=2, o2t=12, m1=.8, m2=.5, cut=2200, res=.65, fenv=2.2, fd=.5, fs=.5, aa=.003, ad=.3, as_=.9, ar=.25, glide=.05, kbd=.5,
  echo=(.36, .4, 5000, .3, 1))
M("Whistle Lead", 'LEAD', o1r=3, o1w=0, m1=.9, cut=6500, res=0, aa=.06, ad=.3, as_=1, ar=.3, glide=.1, vib=.14, lfor=5.5, kbd=.3, rev=(.4, .5, .2))
M("Trance Lead", 'LEAD', voices='unison', o2t=.1, m1=.8, m2=.7, cut=5200, res=.3, fenv=2.0, fd=.2, fs=.7, aa=.002, ad=.2, as_=.8, ar=.3, kbd=.5,
  echo=(.36, .45, 6000, .35, 1), rev=(.55, .4, .25))
M("Poly Lead", 'LEAD', voices='poly', o2t=.08, m1=.7, m2=.6, cut=3800, res=.2, fenv=1.5, fd=.35, fs=.6, aa=.004, ad=.3, as_=.85, ar=.25, kbd=.6,
  cho=(.6, .5, .3), notes=[60, 64, 67])
M("Detune Duo", 'LEAD', o2t=.19, m1=.8, m2=.7, cut=3000, res=.15, fenv=1.0, fd=.4, fs=.7, aa=.006, ad=.3, as_=.9, ar=.25, glide=.06, kbd=.5,
  echo=(.3, .35, 4500, .25, 0))
M("Glide Lead", 'LEAD', o1w=2, o2w=1, pw=.4, m1=.7, m2=.6, cut=3400, res=.3, fenv=1.4, fd=.4, fs=.7, aa=.006, ad=.3, as_=.9, ar=.3, glide=.22, kbd=.5,
  echo=(.4, .4, 4500, .25, 0), rev=(.35, .5, .15))

# ======================= PAD (30-41) =======================
M("Warm Pad", 'PAD', voices='poly', o2t=.09, m1=.75, m2=.75, cut=1400, res=.1, fenv=.6, fa=1.2, fd=1.5, fs=.6, fr=1.5, aa=1.0, ad=1.2, as_=.8, ar=2.2,
  kbd=.4, cho=(.5, .7, .5), rev=(.6, .5, .3))
M("Glass Pad", 'PAD', voices='poly', o1r=3, o1w=0, o2r=2, o2t=.07, m1=.8, m2=.4, cut=6000, res=.25, fenv=.8, fa=1.0, fd=1.5, fs=.8, aa=.8, ad=1, as_=.85, ar=2.5,
  kbd=.5, cho=(.9, .8, .5), rev=(.7, .3, .35))
M("PWM Pad", 'PAD', voices='poly', o1w=2, o2w=2, o2t=.08, pw=.5, pwm=.5, lfor=.35, m1=.7, m2=.6, cut=2200, res=.1, aa=1.0, ad=1, as_=.85, ar=2.0,
  kbd=.4, cho=(.4, .6, .4), rev=(.55, .5, .25))
M("Dark Pad", 'PAD', voices='poly', o1r=1, o2r=1, o2t=.1, m1=.8, m2=.7, cut=600, res=.15, fenv=1.2, fa=2.5, fd=2.5, fs=.5, fr=2.5, aa=2.0, ad=1.5, as_=.8, ar=3.0,
  kbd=.4, rev=(.8, .7, .4))
M("Evolving Pad", 'PAD', voices='poly', o2w=2, o2t=.07, pw=.4, m1=.7, m2=.5, cut=1800, res=.3, flfo=1.6, lfor=.12, aa=1.5, ad=1.5, as_=.85, ar=3.0, kbd=.4,
  echo=(.55, .5, 3000, .3, 1), rev=(.7, .5, .35))
M("Space Pad", 'PAD', voices='poly', o2r=3, o2w=0, o2t=.05, m1=.8, m2=.4, cut=2500, res=.2, aa=1.6, ad=1.5, as_=.85, ar=4.0, kbd=.4,
  echo=(.6, .55, 3500, .35, 1), rev=(.9, .5, .5))
M("Sweep Pad", 'PAD', voices='poly', o2t=.12, m1=.7, m2=.7, cut=500, res=.3, fenv=3.2, fa=3.0, fd=2.0, fs=.45, fr=2.0, aa=.6, ad=1, as_=.85, ar=2.2, kbd=.3,
  cho=(.5, .6, .4), rev=(.6, .5, .3))
M("Soft Pad", 'PAD', voices='poly', o1w=0, o2t=.06, m1=.8, m2=.3, cut=1800, res=0, fa=.8, fd=1, fs=.8, aa=1.2, ad=1, as_=.85, ar=2.5, kbd=.4, rev=(.6, .6, .3))
M("Bright Pad", 'PAD', voices='poly', o2t=.1, m1=.7, m2=.7, cut=5500, res=.15, aa=.7, ad=1, as_=.85, ar=1.6, kbd=.5, cho=(.6, .6, .45), rev=(.5, .4, .25))
M("Ambient Pad", 'PAD', voices='poly', o2r=2, o2w=0, o2t=.07, m1=.8, m2=.5, cut=1500, res=.15, flfo=.6, lfor=.08, aa=3.0, ad=2, as_=.8, ar=5.0, kbd=.4,
  echo=(.7, .6, 2500, .35, 1), rev=(.95, .6, .55))
M("Analog Pad", 'PAD', voices='poly', o2t=.08, m1=.7, m2=.7, cut=2000, res=.15, fenv=.5, fa=.5, fd=1, fs=.7, aa=.5, ad=1, as_=.85, ar=1.4, kbd=.4,
  flg=(.2, .6, .4, .3), rev=(.4, .5, .2))
M("Motion Pad", 'PAD', voices='poly', o1w=2, o2w=1, pw=.5, pwm=.4, lfor=.6, m1=.7, m2=.5, cut=1600, res=.2, flfo=.8, aa=1.0, ad=1, as_=.85, ar=2.0, kbd=.4,
  cho=(.5, .6, .35), rev=(.55, .5, .25))

# ======================= ARCHI (42-49) =======================
M("Strings 1", 'STR', voices='poly', o2t=.1, m1=.7, m2=.7, cut=2600, res=.05, fenv=.4, fa=.3, fd=.5, fs=.8, aa=.35, ad=.4, as_=.85, ar=.8, kbd=.6,
  cho=(.6, .7, .55), rev=(.5, .5, .25))
M("Strings 2 Slow", 'STR', voices='poly', o2t=.09, m1=.7, m2=.7, cut=2000, res=.05, fa=.8, fd=1, fs=.8, aa=.9, ad=.5, as_=.85, ar=1.4, kbd=.6,
  cho=(.5, .7, .5), rev=(.6, .5, .3))
M("Solina", 'STR', voices='poly', o2t=.07, m1=.7, m2=.7, cut=3000, res=.05, aa=.25, ad=.4, as_=.9, ar=.7, kbd=.5, cho=(.5, .9, .6), flg=(.25, .5, .3, .25))
M("Violins", 'STR', voices='poly', o2r=3, o2t=.06, m1=.8, m2=.35, cut=3800, res=.05, fenv=.3, fa=.2, fd=.4, fs=.85, aa=.25, ad=.4, as_=.9, ar=.5, kbd=.8,
  vib=.1, lfor=5.5, rev=(.5, .5, .25))
M("Cellos", 'STR', voices='poly', o1r=1, o2r=2, o2t=.08, m1=.8, m2=.6, cut=1300, res=.05, fenv=.5, fa=.15, fd=.4, fs=.8, aa=.22, ad=.4, as_=.9, ar=.6, kbd=.5,
  vib=.1, lfor=5.2, rev=(.45, .5, .2), notes=[36, 43, 48])
M("Pizzicato", 'STR', voices='poly', m1=.9, cut=3000, res=.05, fenv=1.8, fa=.001, fd=.12, fs=0, fr=.1, aa=.001, ad=.18, as_=0, ar=.15, kbd=.6, rev=(.35, .5, .2))
M("Tremolo Strings", 'STR', voices='poly', o2t=.09, m1=.7, m2=.7, cut=2800, res=.05, aa=.3, ad=.4, as_=.9, ar=.7, kbd=.6, atrem=.55, lfor=6.5,
  cho=(.5, .6, .4), rev=(.55, .5, .25))
M("Orchestra", 'STR', voices='poly', o2t=.1, m1=.7, m2=.6, ms=.2, sub=1, cut=2200, res=.05, fa=.4, fd=.6, fs=.8, aa=.5, ad=.5, as_=.85, ar=1.2, kbd=.6,
  cho=(.4, .6, .4), rev=(.8, .5, .4))

# ======================= OTTONI E FIATI (50-55) =======================
M("Brass 1", 'BRASS', voices='poly', o2t=.08, m1=.7, m2=.7, cut=900, res=.1, fenv=2.8, fa=.06, fd=.25, fs=.55, fr=.15, aa=.03, ad=.2, as_=.85, ar=.18, kbd=.5,
  rev=(.4, .5, .15))
M("Synth Brass 2", 'BRASS', voices='poly', o2w=2, o2t=.1, m1=.7, m2=.5, cut=1100, res=.15, fenv=3.0, fa=.08, fd=.35, fs=.5, fr=.2, aa=.04, ad=.3, as_=.85, ar=.25,
  kbd=.5, cho=(.5, .5, .3), rev=(.4, .5, .15))
M("Trumpet", 'BRASS', o2t=.05, m1=.8, m2=.6, cut=1500, res=.25, fenv=2.2, fa=.05, fd=.15, fs=.6, fr=.12, aa=.04, ad=.2, as_=.9, ar=.15, glide=.03, vib=.08, lfor=5.5,
  kbd=.6, rev=(.35, .5, .15), notes=[67])
M("Sax", 'BRASS', o1w=2, pw=.35, o2r=2, m1=.7, m2=.5, mn=.05, cut=1800, res=.3, fenv=1.4, fa=.04, fd=.3, fs=.6, fr=.15, aa=.04, ad=.3, as_=.9, ar=.18,
  glide=.03, vib=.12, lfor=5.2, kbd=.6, rev=(.35, .5, .15), notes=[60])
M("French Horns", 'BRASS', voices='poly', o2t=.07, m1=.8, m2=.6, cut=700, res=.05, fenv=1.8, fa=.15, fd=.3, fs=.6, fr=.3, aa=.12, ad=.3, as_=.85, ar=.4,
  kbd=.5, rev=(.6, .6, .3))
M("Flute", 'BRASS', o1w=0, m1=.9, mn=.08, cut=2800, res=.08, fenv=.5, fa=.05, fd=.2, fs=.8, aa=.08, ad=.2, as_=.9, ar=.25, vib=.1, lfor=5.0, kbd=.6,
  rev=(.5, .5, .25), notes=[72])

# ======================= TASTIERE (56-65) =======================
M("E.Piano 1", 'KEYS', voices='poly', o1w=0, o2r=3, o2w=0, m1=.9, m2=.35, xmod=.12, cut=3000, res=.05, fenv=1.0, fa=.001, fd=.35, fs=0, fr=.2,
  aa=.002, ad=1.6, as_=.05, ar=.25, kbd=.8, cho=(.7, .4, .35))
M("Rhodes", 'KEYS', voices='poly', o1w=0, o2w=0, o2t=12, m1=.9, m2=.3, xmod=.1, cut=2400, res=.05, fenv=.6, fa=.001, fd=.5, fs=.2, fr=.2,
  aa=.002, ad=2.0, as_=.05, ar=.3, kbd=.8, atrem=.18, lfor=4.8, cho=(.6, .4, .3))
M("Piano", 'KEYS', voices='poly', o2r=2, o2w=2, m1=.9, m2=.25, cut=4000, res=0, fenv=1.2, fa=.001, fd=.25, fs=.1, fr=.2, aa=.001, ad=1.8, as_=0, ar=.35,
  kbd=.9, rev=(.35, .6, .18))
M("Clavinet", 'KEYS', voices='poly', o1w=2, o2w=2, pw=.22, m1=.9, m2=.4, fmode=2, cut=1800, res=.25, fenv=2.2, fa=.001, fd=.12, fs=.2, fr=.1,
  aa=.001, ad=.35, as_=.3, ar=.08, kbd=.8)
M("Organ 1", 'KEYS', voices='poly', o1w=0, o2r=3, o2w=0, m1=.8, m2=.6, sub=1, ms=.5, cut=8000, res=0, aa=.004, ad=.1, as_=1, ar=.06, cho=(1.0, .4, .3))
M("Organ 2 Rock", 'KEYS', voices='poly', o1w=2, pw=.5, o2r=3, o2w=1, m1=.8, m2=.4, sub=1, ms=.4, cut=5500, res=.2, fenv=.5, fa=.001, fd=.2, fs=1, fr=.1,
  aa=.004, ad=.1, as_=1, ar=.08, cho=(1.2, .5, .35))
M("Harpsichord", 'KEYS', voices='poly', o2w=2, o2r=3, m1=.9, m2=.3, cut=5000, res=.1, fenv=1.5, fa=.001, fd=.08, fs=0, fr=.1, aa=.001, ad=.5, as_=0, ar=.12, kbd=.7)
M("Wurly", 'KEYS', voices='poly', o1w=0, o2w=1, m1=.9, m2=.25, cut=2600, res=.15, fenv=.8, fa=.001, fd=.5, fs=.35, fr=.2, aa=.002, ad=1.0, as_=.15, ar=.2,
  kbd=.7, atrem=.22, lfor=5.0)
M("Accordion", 'KEYS', voices='poly', o2t=.14, m1=.7, m2=.7, cut=3000, res=.1, aa=.06, ad=.2, as_=1, ar=.12, kbd=.4, atrem=.15, lfor=6.0, rev=(.4, .5, .2))
M("Harmonica", 'KEYS', o1w=2, pw=.3, o2w=1, m1=.7, m2=.4, mn=.05, fmode=2, cut=2000, res=.1, aa=.05, ad=.2, as_=.9, ar=.2, vib=.08, lfor=5.0, kbd=.6,
  rev=(.35, .5, .15), notes=[67])

# ======================= PLUCK, MALLET, CAMPANE (66-75) =======================
M("Pluck 1", 'PLUCK', voices='poly', m1=.9, cut=1200, res=.2, fenv=3.0, fa=.001, fd=.22, fs=0, fr=.15, aa=.001, ad=.3, as_=0, ar=.15, kbd=.5, rev=(.4, .5, .2))
M("Harp", 'PLUCK', voices='poly', o1w=0, o2r=3, o2w=0, m1=.9, m2=.4, cut=5000, res=0, fenv=.5, fa=.001, fd=.4, fs=0, fr=.3, aa=.001, ad=1.5, as_=0, ar=.5,
  kbd=.8, cho=(.5, .3, .2), rev=(.7, .5, .4))
M("Marimba", 'PLUCK', voices='poly', o1w=0, o2r=3, o2w=0, m1=.9, m2=.3, xmod=.08, cut=2200, res=.15, fenv=2.5, fa=.001, fd=.08, fs=0, fr=.1,
  aa=.001, ad=.35, as_=0, ar=.15, kbd=.9, rev=(.35, .5, .15))
M("Vibes", 'PLUCK', voices='poly', o1w=0, o2w=0, o2t=12, m1=.9, m2=.3, cut=5000, res=0, aa=.001, ad=2.2, as_=0, ar=.6, kbd=.8, atrem=.35, lfor=5.2,
  rev=(.5, .5, .25))
M("Kalimba", 'PLUCK', voices='poly', o1r=3, o1w=0, o2w=0, o2r=3, o2t=12, m1=.9, m2=.25, cut=3500, res=0, fenv=1.5, fa=.001, fd=.1, fs=0, fr=.1,
  aa=.001, ad=.6, as_=0, ar=.25, kbd=.8, rev=(.5, .5, .3))
M("Glass Bell", 'PLUCK', voices='poly', o1r=3, o1w=0, o2r=3, o2w=0, o2t=7, m1=.9, m2=.4, xmod=.35, cut=9000, res=0, aa=.001, ad=3.0, as_=0, ar=2.0, kbd=.8,
  rev=(.8, .3, .4))
M("Xylophone", 'PLUCK', voices='poly', o1r=3, o1w=0, o2r=3, o2w=2, m1=.9, m2=.25, cut=5000, res=.1, fenv=2.0, fa=.001, fd=.05, fs=0, fr=.1,
  aa=.001, ad=.25, as_=0, ar=.1, kbd=1.0)
M("Music Box", 'PLUCK', voices='poly', o1r=3, o1w=0, o2r=3, o2w=0, o2t=12, m1=.9, m2=.3, cut=6000, res=0, aa=.001, ad=1.1, as_=0, ar=.5, kbd=.8,
  echo=(.18, .3, 6000, .2, 0), rev=(.6, .4, .3))
M("Bell Tower", 'PLUCK', voices='poly', o1w=0, o2w=0, o2t=7, m1=.9, m2=.5, xmod=.5, cut=7000, res=0, aa=.001, ad=4.0, as_=0, ar=3.0, kbd=.8, rev=(.85, .3, .45))
M("Steel Drum", 'PLUCK', voices='poly', o1w=0, o2w=0, o2t=12, m1=.9, m2=.4, xmod=.25, cut=2500, res=.1, fenv=1.2, fa=.001, fd=.2, fs=0, fr=.2,
  aa=.001, ad=.6, as_=0, ar=.25, kbd=.8, cho=(.8, .4, .3))

# ======================= VOCI (76-81) =======================
M("Choir Ah", 'VOICE', voices='poly', o2t=.1, m1=.8, m2=.7, fmode=2, cut=900, res=.35, flfo=.25, lfor=4.0, fa=.3, fd=.5, fs=.8, aa=.6, ad=.5, as_=.85, ar=1.2,
  kbd=.6, cho=(.5, .7, .5), rev=(.7, .5, .35))
M("Vox Humana", 'VOICE', voices='poly', o1w=2, pw=.4, o2w=1, m1=.7, m2=.5, fmode=2, cut=1100, res=.15, aa=.25, ad=.4, as_=.9, ar=.6, vib=.1, lfor=5.0, kbd=.6,
  cho=(.5, .6, .4), rev=(.5, .5, .25))
M("Ooh Voice", 'VOICE', voices='poly', o1w=0, o2w=1, m1=.9, m2=.3, cut=1000, res=.15, aa=.5, ad=.5, as_=.9, ar=1.0, kbd=.5, rev=(.6, .6, .3))
M("Male Choir", 'VOICE', voices='poly', o1r=1, o2r=1, o2t=.1, m1=.8, m2=.7, fmode=2, cut=600, res=.3, aa=.5, ad=.5, as_=.85, ar=1.2, kbd=.4, rev=(.7, .5, .35),
  notes=[36, 43, 52])
M("Space Voices", 'VOICE', voices='poly', o2t=.08, m1=.8, m2=.6, fmode=2, cut=1500, res=.35, flfo=1.2, lfor=.25, aa=1.2, ad=1, as_=.85, ar=3.0, kbd=.5,
  echo=(.55, .5, 3500, .35, 1), rev=(.85, .5, .5))
M("Robot Voice", 'VOICE', o1w=2, pw=.45, m1=.8, fmode=2, cut=1300, res=.45, flfo=.6, lfor=7.0, aa=.005, ad=.2, as_=.9, ar=.15, kbd=.3,
  echo=(.15, .4, 3000, .3, 0))

# ======================= RITMICI (82-86) =======================
M("Pulse Gater", 'RHYTHM', voices='poly', o2t=.1, m1=.7, m2=.7, cut=3000, res=.1, atrem=1.0, lfow=3, lfor=5.0, aa=.01, ad=.2, as_=1, ar=.4, kbd=.4,
  echo=(.3, .4, 5000, .3, 1))
M("Throbber", 'RHYTHM', o1r=1, o2r=1, o2t=.1, m1=.8, m2=.6, cut=600, res=.3, flfo=1.0, lfor=2.5, atrem=.8, aa=.01, ad=.2, as_=1, ar=.2, notes=[36])
M("Echo Pluck Seq", 'RHYTHM', voices='poly', m1=.9, cut=1500, res=.25, fenv=3.0, fa=.001, fd=.2, fs=0, fr=.15, aa=.001, ad=.25, as_=0, ar=.15, kbd=.5,
  echo=(.375, .55, 5000, .5, 1), rev=(.4, .5, .2))
M("Rhythmic Pad", 'RHYTHM', voices='poly', o2t=.09, m1=.7, m2=.7, cut=2000, res=.15, atrem=.6, lfow=3, lfor=3.2, aa=.4, ad=1, as_=.9, ar=1.0, kbd=.4,
  echo=(.4, .5, 4000, .3, 1), rev=(.55, .5, .25))
M("Arp Bell Echo", 'RHYTHM', voices='poly', o1r=3, o1w=0, o2r=3, o2w=0, o2t=7, m1=.9, m2=.3, cut=6000, res=0, aa=.001, ad=.5, as_=0, ar=.3, kbd=.8,
  echo=(.3, .6, 6000, .5, 1), rev=(.6, .4, .3))

# ======================= PERCUSSIONI (87-92) =======================
M("Kick", 'PERC', o1r=0, o1w=0, m1=.95, mn=.1, cut=260, res=.45, fenv=2.5, fa=.001, fd=.05, fs=0, fr=.05, aa=.001, ad=.22, as_=0, ar=.05, notes=[36])
M("Snare", 'PERC', o1r=2, o1w=0, o2r=2, o2w=0, o2t=3.5, m1=.6, m2=.4, mn=.9, fmode=2, cut=2500, res=.05, fenv=1.5, fa=.001, fd=.08, fs=0, fr=.08,
  aa=.001, ad=.17, as_=0, ar=.08, rev=(.25, .7, .15), notes=[48])
M("Hi-Hat", 'PERC', o1r=3, o1w=2, o2r=3, o2w=2, o2t=6.5, xmod=.6, m1=.25, m2=.25, mn=.8, fmode=2, cut=9000, res=.05, aa=.001, ad=.05, as_=0, ar=.03, notes=[60])
M("Open Hat", 'PERC', o1r=3, o1w=2, o2r=3, o2w=2, o2t=6.5, xmod=.6, m1=.25, m2=.25, mn=.8, fmode=2, cut=8500, res=.05, aa=.001, ad=.35, as_=0, ar=.2, notes=[60])
M("Tom", 'PERC', voices='poly', o1r=1, o1w=0, m1=.9, mn=.04, cut=700, res=.3, fenv=2.2, fa=.001, fd=.1, fs=0, fr=.1, aa=.001, ad=.45, as_=0, ar=.1, kbd=.4,
  rev=(.3, .6, .12), notes=[48])
M("Clap", 'PERC', m1=0, mn=.9, fmode=2, cut=1500, res=.05, aa=.001, ad=.1, as_=0, ar=.1, echo=(.03, .4, 5000, .45, 0), rev=(.3, .6, .25), notes=[60])

# ======================= EFFETTI SONORI (93-99) =======================
M("Laser", 'FX', o1w=1, m1=.9, vib=12, lfow=3, lfor=1.5, cut=6000, res=.2, aa=.001, ad=.6, as_=0, ar=.2, echo=(.2, .4, 5000, .3, 1), notes=[60])
M("Wind", 'FX', m1=0, mn=.9, fmode=2, cut=700, res=.15, flfo=2.2, lfor=.15, aa=1.8, ad=1, as_=1, ar=2.5, rev=(.7, .5, .4))
M("Riser", 'FX', o2t=.1, m1=.6, m2=.5, mn=.3, cut=200, res=.4, fenv=5.0, fa=5.0, fd=1, fs=1, fr=1, aa=3.0, ad=1, as_=1, ar=1.5, rev=(.6, .5, .3))
M("Engine", 'FX', o1r=0, o2r=1, o2w=2, o2t=-.3, m1=.8, m2=.5, mn=.1, vib=.8, lfor=14, cut=450, res=.2, aa=.1, ad=.2, as_=1, ar=.2, cho=(.5, .6, .3), notes=[36])
M("Siren", 'FX', o1w=0, m1=.9, vib=10, lfor=.55, cut=5000, res=.1, aa=.1, ad=.2, as_=1, ar=.3, rev=(.5, .5, .25), notes=[60])
M("Alien Texture", 'FX', o1w=0, o2t=7, m1=.8, m2=.6, xmod=.9, cut=1500, res=.7, flfo=2.0, lfow=2, lfor=.7, aa=.2, ad=.4, as_=1, ar=1.0,
  echo=(.5, .55, 4000, .4, 1), rev=(.7, .5, .35))
M("Thunder", 'FX', o1r=0, m1=.5, mn=1.0, cut=260, res=.2, fenv=2.5, fa=.04, fd=2.5, fs=.2, fr=2.0, aa=.02, ad=2.5, as_=.3, ar=3.0, rev=(.9, .3, .55),
  echo=(.45, .5, 1500, .3, 0))

assert len(PRESETS) == 94, len(PRESETS)

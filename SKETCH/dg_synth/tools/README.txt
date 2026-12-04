Strumenti per i preset di fabbrica (non fanno parte dello sketch: l'IDE Arduino ignora questa cartella).

  user_presets.txt  i 5 preset dell'utente (slot 1-5: BASS1, BASS2, MELODY, SQUARE, NOISE), esportati dalla scheda; fanno parte dei preset di
                    fabbrica (slot 1-99) e si copiano tali e quali
  presets_def.py    i 94 preset di fabbrica (slot 6..99) per il filtro MOOG, in unita' fisiche: Hz, secondi, ottave, livelli; con la sequenza
                    (bpm, steps: note oppure None per una pausa) dove serve
  presetlib.py      conversione da quei valori ai valori normalizzati, leggendo la tabella vera dei parametri in ../pv_params.h
  gen_factory.py    genera ../pv_factory.h:    python3 gen_factory.py .. ../pv_factory.h gains.json
  factory_check.cpp suona ogni preset con il motore e gli effetti veri (g++ -std=c++17 -O2 -I.. factory_check.cpp) e misura il volume
  level.py          pareggia il volume dei preset di fabbrica (scrive gains.json, che gen_factory.py applica al mixer di ogni preset)
  remake/           come sono stati rifatti i preset per il MOOG: build_defs.py parte dai preset precedenti (presets_def_old.py), riporta il timbro
                    al Moog con il fattore di cutoff trovato misurando lo spettro (fit.csv) e vi applica le scelte di carattere (risonanza,
                    inviluppo, tracking) e i preset nuovi
  dgsynth_receiver.html  pagina per ricevere i preset dalla scheda via USB-MIDI (anche copiata fuori dall'archivio)

Per cambiare un preset di fabbrica: modificarlo in presets_def.py, poi  python3 level.py ..  e rigenerare. In pratica e' piu' semplice
regolarlo sullo strumento e risalvarlo nello stesso slot.

WiFi: pv_web.h / pv_netlogic.h / wifi_config.h sono nella cartella dello sketch (non in tools). Il nome e la password della rete si scrivono
in wifi_config.h sul proprio computer.

Pannello web: webui/webui_template.html e' la pagina di controllo (struttura, stile e codice); webui/gen_webui.py la completa con i parametri di
pv_params.h e le sezioni di pv_ui.h e scrive ../pv_webui.h:  python3 webui/gen_webui.py  (serve presetlib.py, che sta in questa cartella).
Dopo aver cambiato parametri o sezioni dell'interfaccia sullo schermo si rigenera per tenere la pagina allineata.

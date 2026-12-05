# DG-SYNTH

**Sintetizzatore polifonico su ESP32-P4, con touchscreen da 4,3" e case stampato in 3D**

Progetto di **Davide Gatti ([www.survivalhacking.it](https://www.survivalhacking.it))** e **Marco Prunca**
Firmware versione **1.0** — 17 novembre 2026

🎬 **Video del progetto:** [DG029 - Ho costruito un sintetizzatore con un ESP32 e la stampa 3D!](https://youtu.be/GCtIBCy4dyo)

<img width="702" height="508" alt="Screenshot 2026-12-05 alle 23 29 59" src="https://github.com/user-attachments/assets/96d5b2ec-9f70-4732-9ad3-d7cd8a48d8f8" />

---

## Indice

- [Cos'è](#cosè)
- [Caratteristiche](#caratteristiche)
- [Materiale necessario](#materiale-necessario)
- [Case stampato in 3D](#case-stampato-in-3d)
- [Schema elettrico](#schema-elettrico)
- [Montaggio](#montaggio)
- [Programmazione](#programmazione)
- [Primo avvio](#primo-avvio)
- [Uso](#uso)
- [WiFi e controllo dal browser](#wifi-e-controllo-dal-browser)
- [MIDI](#midi)
- [microSD](#microsd)
- [Più DG-SYNTH insieme](#più-dg-synth-insieme)
- [Diagnostica e risoluzione dei problemi](#diagnostica-e-risoluzione-dei-problemi)
- [Opzioni avanzate del firmware](#opzioni-avanzate-del-firmware)
- [Crediti](#crediti)

---

## Cos'è

DG-SYNTH è un sintetizzatore completo costruito attorno al modulo **Guition JC4880P443**. Il modulo ha a bordo un ESP32-P4, un display touch da 4,3" e un ESP32-C6 per il WiFi. Il case è **stampato in 3D**, con fianchi effetto legno e manopole su misura.

Il pannello di controllo è disegnato sullo schermo e si regola **con il dito** oppure con **cinque manopole fisiche** (una principale e quattro assegnabili). Il suono esce dall'**altoparlante integrato** e, in parallelo, da un'**uscita stereo di qualità** su DAC PCM5102A.

Si suona dalla **tastiera sullo schermo**, da una **tastiera MIDI** collegata via USB o presa DIN, oppure con il **sequencer a 16 passi**, la **drum machine** e il **lettore di file MIDI** integrati.

<!-- ![Pannello](images/dgsynth_pannello.jpg) -->

---

## Caratteristiche

### Motore sonoro
- **Polifonia fino a 8 voci**, con modalità **mono**, **unison** e **polifonica**
- **Due oscillatori** con più forme d'onda (impulso compreso), **sub-oscillatore** e **generatore di rumore**
- **Cross-modulazione** tra gli oscillatori
- **Filtro** stile Moog (passa-basso) o **passa-banda**, con risonanza e inviluppo dedicato
- **Inviluppo ADSR** per l'ampiezza
- Campionamento a **48 kHz**
- **Limitatore di voci automatico**: all'avvio il firmware misura quanto costa ogni voce e ogni effetto sulla scheda reale, e regola il numero di voci in modo che il suono non si interrompa mai. Il limite cambia solo quando c'è silenzio, mai a metà di una nota.

### Effetti
- **Chorus**, **flanger**, **eco** (anche ping-pong) e **riverbero**, attivabili insieme
- Le linee di ritardo usano la PSRAM, così non pesano sulla memoria principale

### Preset
- **99 preset di fabbrica** sempre disponibili, integrati nel firmware
- Salvataggio dei **preset personali**, che hanno la precedenza su quelli di fabbrica
- L'**ultimo suono** usato si salva da solo dopo alcuni secondi di calma e viene ripristinato all'accensione
- **Ripristino di fabbrica** dal menu SETTINGS
- Cambio preset anche da MIDI (Program Change)

### Interfaccia
- **Pannello touch** con manopole e pulsanti virtuali
- Due modelli di pannello selezionabili da **SETTINGS → SYNTH MODEL**: **DG-SYNTH** e **Prophet-5**
- **Oscilloscopio** in tempo reale accanto al titolo
- **VU meter** con più stili (si cambiano tenendo premuto il meter)
- **Tastiera a schermo** multi-touch, per suonare anche accordi
- **Sequencer a 16 passi**, con trasposizione dalla tastiera
- **DRUM STATION** (scorrendo il dito verso l'alto): drum machine con pattern salvabili
- **MIDI PLAYER** (scorrendo il dito verso il basso): suona i file MIDI dalla microSD
- Menu in **inglese** e **italiano** (SETTINGS → LANGUAGE)
- Manopole a schermo regolabili trascinando il dito (SETTINGS → TOUCH KNOBS)

### Controlli fisici
- **Manopola principale** (MASTER DIAL), encoder EC11 con pulsante: regola il controllo selezionato
- **4 controller** (CTR1–CTR4), assegnabili a qualunque parametro da **SETTINGS → CONTROLLER ASSIGN**. Al primo avvio sono assegnati a cutoff, risonanza, quantità di inviluppo del filtro e volume.
- I valori girati con le manopole arrivano al suono con una rampa morbida, senza scatti né scricchiolii

### Uscite audio
- **Altoparlante** integrato (mono) tramite il codec ES8311 della scheda, con volume dedicato (manopola **SPK**)
- **Uscita stereo** a 32 bit su DAC **PCM5102A**, con volume separato (manopola **OUT**)

### Connettività
- **USB-MIDI nativo**: il computer vede la scheda come periferica MIDI, senza driver
- **WiFi** con **pannello web** per controllare il synth dal browser e **file manager** per la microSD
- Più DG-SYNTH sullo stesso computer o in rete, ciascuno con il proprio nome

---

## Materiale necessario

| Componente | Q.tà | Link |
|---|---|---|
| Modulo Guition **JC4880P443** (ESP32-P4, display 4,3" touch, ESP32-C6) | 1 | [AliExpress](https://s.click.aliexpress.com/e/_c4MVkpBl) |
| DAC audio **PCM5102A** | 1 | [AliExpress](https://s.click.aliexpress.com/e/_c4nlW14J) |
| Encoder **EC11** con albero da 15 mm | 5 | [AliExpress](https://s.click.aliexpress.com/e/_c3yYvOKJ) |
| Altoparlante **3070** | 1 | [AliExpress](https://s.click.aliexpress.com/e/_c4NQslWX) · [Amazon](https://amzn.to/48bumpJ) |
| Connettore USB-C da pannello 6P | 2 | [AliExpress](https://s.click.aliexpress.com/e/_c4V9HRJx) |
| Connettore USB-C maschio volante 4P | 2 | [AliExpress](https://s.click.aliexpress.com/e/_c2RgfDfL) |
| Cavetto JST 1,25 mm, 10 cm, 2 poli | 1 | [AliExpress](https://s.click.aliexpress.com/e/_DBzkKsz) |
| Cavetto JST 1,25 mm, 10 cm, 4 poli | 1 | [AliExpress](https://s.click.aliexpress.com/e/_DF72N8Z) |
| Connettore femmina 26 poli (header) | 1 | [AliExpress](https://s.click.aliexpress.com/e/_c34HB69z) |
| Filamento **PLA** per il case | — | [Filamentor](https://filamentor.io/?ref=survivalhacking) |
| Stampante Anycubic Kobra S1 MAX | — | [Anycubic](https://tinyurl.com/DGS1MAXC) |


Opzionale: per la presa MIDI DIN serve un circuito di ingresso con optoisolatore.

---

## Case stampato in 3D

Il case, i fianchi e le manopole sono stampati in **PLA**. I fianchi sono in PLA effetto legno, rifiniti con **impregnante per legno**. Nel video la stampa è fatta con una **Anycubic Kobra S1 Max**.

<img width="914" height="646" alt="Screenshot 2026-12-05 alle 23 42 09" src="https://github.com/user-attachments/assets/610534ad-02a7-425f-bbf8-e710c25d5ca1" />
<img width="1255" height="853" alt="Screenshot 2026-12-05 alle 23 39 41" src="https://github.com/user-attachments/assets/8d7cbb63-73f0-4200-b6ba-4f9017aa1134" />

---

## Schema elettrico

<img width="2339" height="1654" alt="dgsynth_schema_completo" src="https://github.com/user-attachments/assets/1361fcaa-f98f-4463-8663-a519e6eca886" />

Lo schema è disponibile anche in PDF: **Schema.pdf**.

---

## Montaggio

### 1. Modulo JC4880P443: rimuovere R70 e R75

Prima di tutto vanno **dissaldate le resistenze SMD R70 e R75** sul retro del modulo, vicino al connettore JST a 4 poli (riquadro rosso nell'immagine).

<img width="1430" height="870" alt="dgsynth_schema_modulo_jc4880p443" src="https://github.com/user-attachments/assets/1c2966a3-f8a3-4b52-9d71-4e864cf9ad25" />

Nella stessa immagine si vedono:
- il **connettore JST a 2 poli** per l'altoparlante, in alto;
- il **connettore JST a 4 poli**, in basso;
- l'**header a 26 poli** su cui arrivano DAC ed encoder, a destra.

### 2. DAC PCM5102A

Il PCM5102A si collega all'header a 26 poli. Sul **retro** della schedina vanno impostati i **4 jumper H1L–H4L** come mostrato in figura.

<img width="1040" height="310" alt="dgsynth_schema_dac_pcm5102a" src="https://github.com/user-attachments/assets/aed4cd8b-70fb-4649-a474-5f65654ae32b" />

| PCM5102A | Funzione |
|---|---|
| VIN | Alimentazione |
| GND | Massa |
| LCK | Word clock (WS) |
| DIN | Dati audio |
| BCK | Bit clock |
| SCK | A massa (il DAC usa il suo PLL interno) |

All'accensione il DAC emette un breve **"bip" a 440 Hz**: se lo senti dall'uscita esterna, è collegato bene.

### 3. Encoder

Sono cinque encoder EC11: il **MASTER DIAL** (con pulsante) e i controller **CTR1–CTR4**. Il comune di ogni encoder va a **massa** e non servono resistenze, perché il firmware usa i pull-up interni.

<img width="1110" height="280" alt="dgsynth_schema_encoder" src="https://github.com/user-attachments/assets/5050eb28-0a27-40ac-bae3-5e9aa38a45ab" />

<img width="500" height="420" alt="dgsynth_schema_master_dial" src="https://github.com/user-attachments/assets/90969264-0869-4809-8672-4fb425458b29" />

Pin predefiniti dei controller:

| Controller | Pin A | Pin B |
|---|---|---|
| CTR1 | GPIO 29 | GPIO 30 |
| CTR2 | GPIO 34 | GPIO 32 |
| CTR3 | GPIO 52 | GPIO 35 |
| CTR4 | GPIO 26 | GPIO 27 |

> ⚠️ **GPIO 34 e 35 sono pin di strapping** (il 35 è anche il tasto BOOT). Se un encoder si trova con il contatto chiuso proprio all'accensione, la scheda può partire in modalità programmazione. Basta girare un po' l'encoder e riavviare.

### 4. Altoparlante e prese USB-C

L'**altoparlante 3070** va sul connettore JST a 2 poli. Le **due prese USB-C da pannello** si collegano ai connettori maschi volanti, che si innestano nelle porte USB-C del modulo: così le prese sono accessibili dall'esterno del case.

<img width="1090" height="700" alt="dgsynth_schema_usbc_altoparlante" src="https://github.com/user-attachments/assets/5dee9d53-699a-48fa-bd2e-3159385a2c44" />


### 5. microSD

Inserisci la microSD (formattata **FAT32**) nello slot del modulo.

<img width="729" height="552" alt="Screenshot 2026-12-05 alle 23 45 46" src="https://github.com/user-attachments/assets/10595f66-8128-4891-a566-9da7a4c64031" />
<img width="700" height="444" alt="Screenshot 2026-12-05 alle 23 45 59" src="https://github.com/user-attachments/assets/a71a9629-ae70-4273-8282-854512e33059" />

---

## Programmazione

### Arduino IDE

1. Installa il core **esp32** di Espressif dal Gestore schede.
2. Seleziona la scheda **ESP32P4 Dev Module**.
3. Imposta il menu **Strumenti** così:

| Opzione | Valore |
|---|---|
| USB CDC On Boot | **Disabled** |
| Chip Variant | **Before v3.00** |
| Core Debug Level | None |
| USB DFU On Boot | Disabled |
| Erase All Flash Before Sketch Upload | Disabled |
| Flash Frequency | 80MHz |
| Flash Mode | QIO |
| Flash Size | **16MB (128Mb)** |
| JTAG Adapter | Disabled |
| USB Firmware MSC On Boot | Disabled |
| Partition Scheme | **Huge APP (3MB No OTA/1MB SPIFFS)** |
| PSRAM | **Enabled** |
| Upload Mode | UART0 / Hardware CDC |
| Upload Speed | 921600 |
| USB Mode | **USB-OTG (TinyUSB)** |

4. Apri `dg_synth.ino` e clicca **Upload**.

> **USB Mode deve essere "USB-OTG (TinyUSB)"**: solo così la scheda compare al computer come periferica MIDI. Con "Hardware CDC and JTAG" il MIDI USB si disattiva da solo.

### Programmazione dal browser

Il firmware si può caricare anche senza Arduino IDE, dalla pagina **WEB Programming** indicata nella descrizione del video.

<!-- Inserisci qui il link completo alla pagina di programmazione web -->

### Ricaricare il firmware senza premere BOOT

Una volta installato il firmware, non serve più aprire il case per premere BOOT:

- tieni premuto il **titolo DG-SYNTH** sullo schermo per **3 secondi**, oppure
- invia il comando dalla pagina `dgsynth_receiver.html`.

La scheda mostra **FLASH MODE** e si riavvia in modalità programmazione. Clicca **Upload** nell'IDE e, a caricamento finito, premi **RESET**.

---

## Primo avvio

All'accensione DG-SYNTH:
1. misura le prestazioni della scheda (voci ed effetti) e calcola quante voci può suonare;
2. emette il "bip" di prova sull'uscita esterna;
3. carica il pannello e l'ultimo suono usato.

Il titolo sullo schermo mostra il nome della scheda, ad esempio **DG-SYNTH.00**.

---

## Uso

### Gesti principali

| Gesto | Azione |
|---|---|
| Tocco su una manopola o un pulsante | Seleziona o regola il controllo |
| Manopola principale | Regola il controllo selezionato |
| Scorrimento verso l'**alto** | Apre la **DRUM STATION** |
| Scorrimento verso il **basso** | Apre il **MIDI PLAYER** |
| Titolo **DG-SYNTH** tenuto premuto 3 s | Modalità programmazione (FLASH MODE) |
| Tocco sul testo di rete accanto al titolo | Schermata WiFi |
| VU meter tenuto premuto | Cambia lo stile del meter |

### Sequencer

Il sequencer a **16 passi** suona con il preset corrente. Con la trasposizione attiva, i tasti suonati sulla tastiera (a schermo o MIDI) spostano la sequenza di tonalità invece di suonare note.

### DRUM STATION

Drum machine con pattern modificabili. I pattern si salvano da soli nella memoria della scheda, a batteria ferma.

### MIDI PLAYER

Riproduce i file MIDI dalla microSD:
- la parte di batteria (canale 10) suona con il kit interno;
- il tasto **NO FX** spegne temporaneamente gli effetti senza cambiare il preset;
- un brano si può **esportare in WAV** sulla microSD, con il suono del preset scelto.

### Menu SETTINGS

| Voce | Funzione |
|---|---|
| SYNTH MODEL | Modello del pannello: DG-SYNTH o Prophet-5 |
| CONTROLLER ASSIGN | Assegna un parametro a ciascuno dei controller CTR1–CTR4 |
| DEVICE ID | Numero della scheda (00–99), che compare nel nome |
| LANGUAGE | Inglese o italiano |
| TOUCH KNOBS | Comportamento delle manopole a schermo |
| SYSTEM | Informazioni di sistema e diagnostica |
| FACTORY RESET | Riporta i preset a quelli di fabbrica |

---

## WiFi e controllo dal browser

Il WiFi passa dall'ESP32-C6 integrato nel modulo. La rete si configura in tre modi:

- **dal display**: tocca il testo di rete accanto al titolo, scegli la rete e inserisci la password con la tastiera a schermo;
- **dal computer**: con la pagina `dgsynth_receiver.html`, collegando la scheda via USB;
- **nel codice**: scrivendo nome e password della rete nel file `wifi_config.h`.

Una volta collegato, l'**indirizzo IP** compare accanto al titolo. Aprendolo nel browser si trovano:

- il **pannello web**, per regolare il suono, caricare e salvare preset e avviare il sequencer;
- il **file manager** della microSD, all'indirizzo `http://<IP>/files`.

Sulla rete la scheda si chiama **dgsynth-XX**, dove XX è il Device ID.

<!-- ![Pannello web](images/dgsynth_web.jpg) -->

---

## MIDI

| Ingresso | Note |
|---|---|
| **USB-MIDI** | Porta USB-C ad alta velocità. Il computer vede la periferica **DG-SYNTH.XX** |
| **MIDI DIN** | 31250 baud su GPIO 52 (non disponibile se il controller 3 è attivo) |

Messaggi riconosciuti:
- **Note On / Note Off**, anche dalla tastiera a schermo;
- **Program Change**: richiama i preset;
- **CC 7**: volume generale;
- **CC** sui parametri del suono, che muovono anche le manopole a schermo;
- **CC 117, 118, 119**: comandi usati dalla pagina `dgsynth_receiver.html` (informazioni di rete, modalità programmazione, esportazione dei preset).

---

## microSD

La microSD (**FAT32**) serve per:
- i file MIDI del **MIDI PLAYER**;
- i file **WAV** esportati;
- il **file manager** via WiFi.

Senza microSD il sintetizzatore funziona comunque.

---

## Più DG-SYNTH insieme

Ogni scheda ha un **Device ID** da 00 a 99 (SETTINGS → DEVICE ID). Il numero compare:
- nel nome USB-MIDI (**DG-SYNTH.07**, ad esempio);
- nel nome di rete (**dgsynth-07**);
- nel titolo sullo schermo.

Ogni scheda ha anche un numero di serie USB unico, così il computer non le confonde. Con ID diversi puoi collegare più DG-SYNTH allo stesso computer e suonarli insieme come un piccolo rack.

---

## Diagnostica e risoluzione dei problemi

### Avvio pulito
Tieni premuta la **manopola principale** all'accensione: il synth parte senza ripristinare l'ultimo suono e senza WiFi né microSD. Sullo schermo compare **SAFE START** per qualche secondo.

### Protezione dai riavvii continui
Se la scheda si riavvia più volte per un errore, all'avvio successivo parte in modalità sempre più ridotta (**SAFE MODE 1, 2, 3**):
1. senza ultimo suono, WiFi e microSD, e con lo schermo meno luminoso;
2. anche senza memoria dei preset;
3. solo audio e MIDI, senza display.

### Bip diagnostici
Dopo un crash la scheda segnala cosa è successo con dei bip. Prima suona il **motivo**, poi, dopo una pausa, il **punto dell'avvio** in cui si era arrivati.

| Bip (motivo) | Significato |
|---|---|
| 1 | Alimentazione insufficiente (brownout) |
| 2 | Crash |
| 3 | Watchdog interrupt |
| 4 | Watchdog task |
| 5 | Altro watchdog |

| Bip (punto) | Fase |
|---|---|
| 1 | Avvio |
| 2 | Motore DSP |
| 3 | Audio |
| 4 | Display |
| 5 | Memoria dei preset |
| 6 | Preset di fabbrica |
| 7 | Pannello e ultimo suono |
| 8 | Touch e USB |
| 9 | In funzione |

### Schermata SYSTEM
In **SETTINGS → SYSTEM** trovi:
- versione del firmware;
- Device ID e stato del touch;
- motivo dell'ultimo reset;
- stato degli encoder (girando un encoder il suo contatore deve salire; se non sale, controlla il cablaggio);
- memoria libera, carico del processore audio e blocchi audio in ritardo;
- dati dell'ultimo crash, se registrato.

### Problemi comuni

| Problema | Cosa controllare |
|---|---|
| Lo schermo si vede ma non risponde al tocco (scritta **NO TOUCH**) | Cablaggio: un encoder o un filo in corto può bloccare il touch |
| La scheda si riavvia quando il volume dell'altoparlante è alto | Alimentazione insufficiente: usa un alimentatore migliore o abbassa `PV_SPK_MAX` |
| La scheda parte in modalità programmazione da sola | Un encoder su GPIO 34/35 è in posizione chiusa: giralo e riavvia |
| Il computer non vede il MIDI | **USB Mode** deve essere *USB-OTG (TinyUSB)*; usa la porta USB-C ad alta velocità |
| Il MIDI DIN non funziona | Controlla che il controller 3 non sia attivo (GPIO 52) |
| La scheda si riavvia di continuo con dati vecchi | Cambia `PV_STORAGE_FORMAT_ID` (vedi sotto) |

---

## Opzioni avanzate del firmware

All'inizio di `dg_synth.ino`:

| Impostazione | Funzione |
|---|---|
| `PV_STORAGE_FORMAT_ID` | Se lo cambi (es. da 0 a 1) e ricarichi il firmware, la memoria dei preset viene cancellata e ricreata con i 99 preset di fabbrica. Il WiFi salvato non si cancella |
| `PV_CTLn_A` / `PV_CTLn_B` | Pin del controller n (1–4) |
| `PV_CTLn_ON` | `0` disattiva il controller n |
| `PV_CTLn_REV` | `1` inverte il senso di rotazione del controller n |
| `PV_SCOPE` | `1` mostra l'oscilloscopio, `0` lo nasconde |
| `PV_SCOPE_POST_FX` | `0` oscilloscopio sul suono puro, `1` sul suono dopo gli effetti |
| `PV_WIFI` | `1` WiFi attivo, `0` disattivato |
| `PV_EXT_I2S` | `1` attiva l'uscita sul DAC esterno |
| `PV_EXT_BEEP` | `1` "bip" di prova all'avvio sull'uscita esterna |
| `PV_EXT_TEST_TONE` | `1` invia un La 440 continuo all'uscita esterna, per verificare disturbi |
| `PV_EXT_MCK` | Pin che fornisce il clock al PCM5102A (`-1` = nessuno, SCK a massa) |
| `PV_SPK_MAX` / `PV_EXT_MAX` | Livello massimo dell'altoparlante e dell'uscita esterna |
| `PV_DMA_COUNT` | Buffer audio: meno buffer = meno latenza |
| `PV_DIAG` | `1` attiva i contatori di diagnostica accanto al titolo |

---

## Crediti

- **Davide Gatti** — [Survival Hacking](https://www.survivalhacking.it): progetto, hardware e firmware
- **Marco Prunca**: co-autore e design

## Licenza

Questo progetto è distribuito con licenza
**Creative Commons – Attribuzione – Non Commerciale 4.0 Internazionale (CC BY-NC 4.0)**.

Puoi condividerlo e modificarlo liberamente, **citando l’autore**
(Davide Gatti / [survivalhacking](https://github.com/survivalhacking)) e **senza scopi commerciali**.

🔗 [https://creativecommons.org/licenses/by-nc/4.0/](https://creativecommons.org/licenses/by-nc/4.0/)


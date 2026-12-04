# DG-SYNTH

**Sintetizzatore stile CS30 su ESP32-P4, con touchscreen da 4,3" (Guition JC4880P443)**

Progetto di **Davide Gatti (Survival Hacking)** e **Marco Prunca**
Versione **1.0** — 17 novembre 2026
[www.survivalhacking.it](https://www.survivalhacking.it)

---

## Cos'è

DG-SYNTH è un sintetizzatore completo che gira su un modulo Guition JC4880P443 (ESP32-P4 con display touch da 4,3" e coprocessore ESP32-C6 per il WiFi). Il pannello di controllo è disegnato sullo schermo e si regola con il dito o con le manopole fisiche. Il suono esce dall'altoparlante integrato e, in parallelo, da un DAC esterno stereo di qualità (PCM5102A).

Si suona con la tastiera sullo schermo, con una tastiera MIDI collegata via USB o via presa DIN, oppure con il sequencer e il lettore di file MIDI integrati.

---

## Caratteristiche

### Suono
- **Due oscillatori** con più forme d'onda (impulso compreso), **sub-oscillatore**, **rumore** e **cross-modulazione**
- **Filtro** stile Moog (passa-basso) o **passa-banda**, con risonanza e inviluppo dedicato
- **Inviluppo ADSR**
- Modalità **mono**, **unison** e **polifonica**: il numero di voci viene calcolato all'avvio misurando le prestazioni reali della scheda, così il suono non si interrompe mai
- **Effetti**: chorus, flanger, eco (anche ping-pong) e riverbero

### Preset
- **99 preset di fabbrica** e salvataggio dei preset personali
- L'**ultimo suono** usato si salva da solo e viene ripristinato all'accensione
- **Ripristino di fabbrica** dal menu SETTINGS

### Interfaccia
- **Pannello touch** con manopole e pulsanti; nel menu SETTINGS si sceglie anche l'aspetto del pannello (SYNTH MODEL)
- **Oscilloscopio** in tempo reale accanto al titolo e **VU meter** (lo stile si cambia tenendolo premuto)
- **Tastiera a schermo** multi-touch, per suonare anche accordi
- **Sequencer** con trasposizione dalla tastiera
- **DRUM STATION** (scorrendo il dito verso l'alto): drum machine con pattern salvabili
- **MIDI PLAYER** (scorrendo il dito verso il basso): suona i file MIDI dalla microSD, con batteria sul canale 10, tasto NO FX ed esportazione in WAV
- Menu in **inglese** e **italiano**

### Controlli fisici
- **Manopola principale** (MASTER DIAL, encoder EC11 con pulsante): regola il controllo selezionato
- **4 controller aggiuntivi** (CTR1–CTR4), assegnabili a qualunque parametro dal menu **SETTINGS → CONTROLLER ASSIGN**. All'inizio sono assegnati a cutoff, risonanza, quantità di inviluppo del filtro e volume.

### MIDI
- **USB-MIDI nativo**: collegato al computer compare come periferica **DG-SYNTH.XX**, senza driver
- **Presa MIDI DIN** (31250 baud)
- Program Change per richiamare i preset e CC7 per il volume generale
- Più DG-SYNTH sullo stesso computer: ognuno ha il suo **Device ID** (00–99, menu SETTINGS) e quindi un nome diverso

### Uscite audio
- **Altoparlante** integrato (mono), tramite il codec ES8311 della scheda, con il suo volume (manopola SPK)
- **Uscita esterna stereo** a 32 bit su DAC **PCM5102A**, con volume separato (manopola OUT). All'accensione emette un breve "bip" a 440 Hz solo su questa uscita: se lo senti, il DAC è collegato bene.

### WiFi e pagina web
- WiFi tramite l'ESP32-C6 della scheda, con **pannello web** per controllare il synth e caricare o salvare preset dal browser
- **File manager** per la microSD all'indirizzo `http://<IP-della-scheda>/files`
- La rete si configura dal display (toccando il testo di rete accanto al titolo), dal file `wifi_config.h` oppure dalla pagina `dgsynth_receiver.html` via USB-MIDI

---

## Materiale necessario

| Componente | Q.tà | Link |
|---|---|---|
| Modulo Guition **JC4880P443** (ESP32-P4, display 4,3") | 1 | [AliExpress](https://s.click.aliexpress.com/e/_c4MVkpBl) |
| DAC **PCM5102A** | 1 | [AliExpress](https://s.click.aliexpress.com/e/_c4nlW14J) |
| Encoder **EC11** 15 mm | 5 | [AliExpress](https://s.click.aliexpress.com/e/_c3yYvOKJ) |
| Altoparlante **3070** | 1 | [AliExpress](https://s.click.aliexpress.com/e/_c4NQslWX) · [Amazon](https://amzn.to/48bumpJ) |
| Connettore USB-C da pannello 6P | 2 | [AliExpress](https://s.click.aliexpress.com/e/_c4V9HRJx) |
| Connettore USB-C maschio volante 4P | 2 | [AliExpress](https://s.click.aliexpress.com/e/_c2RgfDfL) |
| Cavetti JST 1,25 mm, 10 cm, 2 poli | 1 | [AliExpress](https://s.click.aliexpress.com/e/_DBzkKsz) |
| Cavetti JST 1,25 mm, 10 cm, 4 poli | 1 | [AliExpress](https://s.click.aliexpress.com/e/_DF72N8Z) |
| Connettore femmina 26 poli (header) | 1 | [AliExpress](https://s.click.aliexpress.com/e/_c34HB69z) |

---

## Montaggio

Lo schema completo dei collegamenti è nel file **Schema.pdf**. I punti principali:

- **Sul modulo JC4880P443 vanno rimosse le resistenze R70 e R75** (indicate in rosso nello schema).
- Il **PCM5102A** si collega all'header a 26 poli. I **jumper H1L–H4L sul retro** del PCM5102A vanno impostati come mostrato nello schema.
- L'**altoparlante** va sul connettore JST a 2 poli.
- Le due porte **USB-C da pannello** si collegano con i connettori maschi volanti e portano all'esterno le prese della scheda.
- **Encoder**: il comune va a massa e non servono resistenze (si usano i pull-up interni). Pin predefiniti dei controller:

| Controller | Pin A / B |
|---|---|
| CTR1 | GPIO 29 / 30 |
| CTR2 | GPIO 34 / 32 |
| CTR3 | GPIO 52 / 35 |
| CTR4 | GPIO 26 / 27 |

> ⚠️ **GPIO 52 è anche l'ingresso MIDI DIN**: se il controller 3 è attivo, il MIDI DIN è disattivato (il MIDI USB continua a funzionare).
> ⚠️ **GPIO 34 e 35 sono pin di strapping**: se un encoder si trova in una posizione con il contatto chiuso proprio all'accensione, la scheda può partire in modalità programmazione. Basta ruotare leggermente l'encoder e riavviare.
> I GPIO 7 e 8 sono il bus I2C di codec e touch e non possono essere usati per gli encoder.

I pin si possono cambiare all'inizio di `dg_synth.ino` (`PV_CTLn_A` / `PV_CTLn_B`). `PV_CTLn_ON 0` disattiva un controller, `PV_CTLn_REV 1` ne inverte il senso.

---

## Compilazione (Arduino IDE)

Scheda **ESP32P4 Dev Module** (core `esp32` di Espressif), con queste impostazioni nel menu **Strumenti**:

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

**USB Mode** deve essere *USB-OTG (TinyUSB)*: solo così la scheda compare al computer come periferica MIDI.

---

## Uso

### Caricare un nuovo firmware senza premere BOOT
Tieni premuto il **titolo DG-SYNTH** sullo schermo per **3 secondi**: la scheda si riavvia in modalità programmazione. Clicca **Upload** nell'IDE e, a caricamento finito, premi **RESET**. La stessa funzione si può attivare a distanza dalla pagina `dgsynth_receiver.html`.

### Avvio pulito
Tieni premuta la **manopola principale** all'accensione: il synth parte senza ripristinare l'ultimo suono e senza WiFi né microSD. È utile se qualcosa non funziona.

### Protezione dai crash
Se la scheda si riavvia più volte di seguito per un errore, si avvia da sola in modalità sempre più ridotta (SAFE MODE) e segnala con dei **bip** il motivo e il punto dell'avvio in cui si è bloccata. I dettagli si leggono nel menu **SETTINGS → SYSTEM**.

### Cancellare la memoria dei preset
Se la scheda contiene dati vecchi o danneggiati, cambia il numero `PV_STORAGE_FORMAT_ID` in `dg_synth.ino` (ad esempio da 0 a 1) e ricarica il firmware. Al prossimo avvio la memoria dei preset viene rifatta da zero con i 99 preset di fabbrica. Il WiFi salvato non si cancella.

---

## microSD

La microSD (formattata **FAT32**) serve per il **MIDI PLAYER**, per l'esportazione dei brani in WAV e per il file manager via WiFi. Senza microSD il sintetizzatore funziona comunque.

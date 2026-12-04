// pv_input_esp.h - Encoder rotativo con pulsante su ESP32-P4, piu' 4 encoder aggiuntivi ("controller").
// Pin in pv_board.h. La decodifica e l'antirimbalzo sono in pv_encoder.h.
//
// L'encoder si legge CAMPIONANDO i due contatti ogni 0,5 ms da un timer (esp_timer, task sul core 0), non con
// le interruzioni: un contatto meccanico rimbalza a ogni scatto e con le interruzioni ogni rimbalzo e' un interrupt
// (centinaia per scatto); campionando i rimbalzi vengono scartati dal campionatore e non si interrompe mai nessun task.
// PV_ENC_USE_ISR 1 riporta la lettura a interruzioni (solo per confronto).
#pragma once
#include <Arduino.h>
#include "driver/gpio.h"
#include "esp_timer.h"
#include "esp_rom_sys.h"
#include "pv_board.h"
#include "pv_encoder.h"

// ===== ENCODER AGGIUNTIVI (CONTROLLER 1-4) =====
// MODO A PIN SEPARATI (PV_CTL_MATRIX 0, predefinito): vedi sotto. Il modo a matrice qui descritto NON si usa piu' (scelta utente 06/11), resta solo nel codice.
// MODO A MATRICE (PV_CTL_MATRIX 1): 4 encoder con 6 soli pin. Il filo comune di ogni encoder (quello che prima andava a massa) va a un GPIO suo; tutti i
// terminali A degli encoder si uniscono su un GPIO (PV_CTLM_A) e tutti i terminali B su un altro (PV_CTLM_B). Nessun filo va a massa e non servono resistenze (pull-up
// interni su A e B). Il firmware porta a massa UN comune alla volta (gli altri restano scollegati, alta impedenza) e legge A e B: in quel momento A e B sono quelli di
// quell'encoder. Passa i quattro encoder in sequenza ogni 0,5 ms. Condizione: gli encoder devono avere i contatti APERTI a riposo (A e B non in contatto con il comune nel punto
// di scatto). Limite: se un encoder ha entrambi i contatti chiusi (a meta' di uno scatto), gli altri encoder in movimento in quel momento sono ambigui (un contatto chiuso di un
// encoder si vede anche negli altri): con due encoder girati insieme si perde qualche scatto (circa il 10-15%), raramente se ne conta uno di segno sbagliato; un encoder girato
// da solo (anche con gli altri fermi) e' perfetto.
// MODO A PIN SEPARATI (PV_CTL_MATRIX 0): ogni encoder ha i suoi due pin PV_CTLn_A e PV_CTLn_B e il comune a massa.
#ifndef PV_CTL_MATRIX
#define PV_CTL_MATRIX 0
#endif
#ifndef PV_CTLM_A
#define PV_CTLM_A 29        // linea A in comune a tutti gli encoder
#endif
#ifndef PV_CTLM_B
#define PV_CTLM_B 30        // linea B in comune a tutti gli encoder
#endif
#ifndef PV_CTLM_COM1
#define PV_CTLM_COM1 32     // comune dell'encoder / controller 1
#endif
#ifndef PV_CTLM_COM2
#define PV_CTLM_COM2 34     // comune del controller 2 (pin di strapping: in matrice non e' mai tirato a massa all'avvio)
#endif
#ifndef PV_CTLM_COM3
#define PV_CTLM_COM3 35     // comune del controller 3 (strapping e tasto BOOT)
#endif
#ifndef PV_CTLM_PRECHARGE_US
#define PV_CTLM_PRECHARGE_US 2   // microsecondi in cui A e B sono portati a livello alto prima di ogni lettura
#endif
#ifndef PV_CTLM_SETTLE_US
#define PV_CTLM_SETTLE_US 3      // microsecondi di attesa dopo aver portato a massa il comune, prima di leggere (aumentare a 6-10 se con fili lunghi le letture sono instabili)
#endif
#ifndef PV_CTLM_COM4
#define PV_CTLM_COM4 52     // comune del controller 4 (e' anche il MIDI DIN: il MIDI DIN si spegne)
#endif

// Ognuno e' assegnabile a un controllo del pannello (menu SETTINGS -> CONTROLLER ASSIGN). Contatti verso GND, senza resistenze: si usano i pull-up interni.
// Pin A e B di ogni controller e interruttore ON; si possono ridefinire nello sketch PRIMA degli include. Il senso di rotazione si inverte con PV_CTLn_REV 1.
// ATTENZIONE ai pin: GPIO7 e GPIO8 sono il bus I2C del codec audio e del touch (un encoder li' li manderebbe in conflitto: il firmware lo rifiuta da solo);
// GPIO52 e' l'ingresso MIDI DIN (UART): se un controller lo usa il MIDI DIN viene spento; GPIO34 e GPIO35 sono pin di strapping (35 e' anche il tasto BOOT):
// se il contatto dell'encoder e' chiuso all'accensione la scheda puo' partire in modalita' download (basta muovere l'encoder e riavviare).
#ifndef PV_CTL1_ON
#define PV_CTL1_ON 1
#endif
#ifndef PV_CTL1_A
#define PV_CTL1_A 29
#endif
#ifndef PV_CTL1_B
#define PV_CTL1_B 30
#endif
#ifndef PV_CTL2_ON
#define PV_CTL2_ON 1
#endif
#ifndef PV_CTL2_A
#define PV_CTL2_A 34       // pin di strapping
#endif
#ifndef PV_CTL2_B
#define PV_CTL2_B 32
#endif
#ifndef PV_CTL3_ON
#define PV_CTL3_ON 1
#endif
#ifndef PV_CTL3_A
#define PV_CTL3_A 52       // e' anche l'ingresso MIDI DIN: con questo controller attivo il MIDI DIN si spegne
#endif
#ifndef PV_CTL3_B
#define PV_CTL3_B 35       // pin di strapping e tasto BOOT
#endif
#ifndef PV_CTL4_ON
#define PV_CTL4_ON 1
#endif
#ifndef PV_CTL4_A
#define PV_CTL4_A 26       // (GPIO 7/8 sono il bus I2C: il firmware rifiuta un controller su quei pin)
#endif
#ifndef PV_CTL4_B
#define PV_CTL4_B 27
#endif
#ifndef PV_CTL1_REV
#define PV_CTL1_REV 0
#endif
#ifndef PV_CTL2_REV
#define PV_CTL2_REV 0
#endif
#ifndef PV_CTL3_REV
#define PV_CTL3_REV 0
#endif
#ifndef PV_CTL4_REV
#define PV_CTL4_REV 0
#endif
#ifndef PV_ENC_REVERSE
#define PV_ENC_REVERSE 1      // 1 = inverte il senso di rotazione dell'encoder principale (cosi' com'e' cablato). I controller 1-4 vanno nel verso giusto senza inversione (03/12: 1-3 non piu' invertiti)
#endif
#ifndef PV_ENC_USE_ISR
#define PV_ENC_USE_ISR 0
#endif
#ifndef PV_ENC_SAMPLE_US
#define PV_ENC_SAMPLE_US 500   // periodo di campionamento: un nuovo stato vale se resta uguale per due campioni (1 ms)
#endif

namespace pvi {

// ---- controller aggiuntivi: pin e stato (decisi a tempo di compilazione) ----
static const int CTL_N = 4;
static const int ctlPinA[CTL_N] = {PV_CTL1_A, PV_CTL2_A, PV_CTL3_A, PV_CTL4_A};
static const int ctlPinB[CTL_N] = {PV_CTL1_B, PV_CTL2_B, PV_CTL3_B, PV_CTL4_B};
static const bool ctlWanted[CTL_N] = {PV_CTL1_ON != 0, PV_CTL2_ON != 0, PV_CTL3_ON != 0, PV_CTL4_ON != 0};
static const bool ctlRev[CTL_N] = {PV_CTL1_REV != 0, PV_CTL2_REV != 0, PV_CTL3_REV != 0, PV_CTL4_REV != 0};
static constexpr bool isI2cPin(int p) { return p == PV_PIN_I2C_SDA || p == PV_PIN_I2C_SCL; }
static constexpr bool pinsOk(int a, int b) { return a >= 0 && b >= 0 && a != b; }
// Il controller e' attivo se voluto, con due pin validi e diversi, e NON sul bus I2C (i pin del codec audio e del touch)
static constexpr bool ctlActive(int on, int a, int b) { return on != 0 && pinsOk(a, b) && !isI2cPin(a) && !isI2cPin(b); }
#if PV_CTL_MATRIX
static const int mxCom[CTL_N] = {PV_CTLM_COM1, PV_CTLM_COM2, PV_CTLM_COM3, PV_CTLM_COM4};
// In matrice un controller e' attivo se voluto, con comune valido e diverso da A, da B e dagli altri comuni, e nessun pin sul bus I2C
static constexpr bool mxActive(int on, int com, int a, int b) { return on != 0 && pinsOk(a, b) && com >= 0 && com != a && com != b && !isI2cPin(a) && !isI2cPin(b) && !isI2cPin(com); }
static const bool ctlOn[CTL_N] = {mxActive(PV_CTL1_ON, PV_CTLM_COM1, PV_CTLM_A, PV_CTLM_B), mxActive(PV_CTL2_ON, PV_CTLM_COM2, PV_CTLM_A, PV_CTLM_B), mxActive(PV_CTL3_ON, PV_CTLM_COM3, PV_CTLM_A, PV_CTLM_B), mxActive(PV_CTL4_ON, PV_CTLM_COM4, PV_CTLM_A, PV_CTLM_B)};
// Testo di stato di un controller (la schermata mostra solo se e' attivo). Restituisce true se e' attivo.
static bool ctlInfo(int i, char* out, size_t n) {
  if (i < 0 || i >= CTL_N) { snprintf(out, n, "-"); return false; }
  if (!ctlWanted[i]) { snprintf(out, n, "OFF IN FIRMWARE"); return false; }
  if (isI2cPin(PV_CTLM_A) || isI2cPin(PV_CTLM_B) || isI2cPin(mxCom[i])) { snprintf(out, n, "BLOCKED: I2C PIN"); return false; }
  if (!ctlOn[i]) { snprintf(out, n, "PINS NOT VALID"); return false; }
  snprintf(out, n, "MATRIX A=%d B=%d COM=%d", PV_CTLM_A, PV_CTLM_B, mxCom[i]);
  return true;
}
// Pin dell'ingresso MIDI DIN: -1 (spento) se un pin della matrice e' lo stesso, altrimenti PV_PIN_MIDI_RX
static int midiRxPin() {
  bool any = false; for (int i = 0; i < CTL_N; ++i) if (ctlOn[i]) any = true;
  if (!any) return PV_PIN_MIDI_RX;
  if (PV_CTLM_A == PV_PIN_MIDI_RX || PV_CTLM_B == PV_PIN_MIDI_RX) return -1;
  for (int i = 0; i < CTL_N; ++i) if (ctlOn[i] && mxCom[i] == PV_PIN_MIDI_RX) return -1;
  return PV_PIN_MIDI_RX;
}
#else
static const bool ctlOn[CTL_N] = {ctlActive(PV_CTL1_ON, PV_CTL1_A, PV_CTL1_B), ctlActive(PV_CTL2_ON, PV_CTL2_A, PV_CTL2_B), ctlActive(PV_CTL3_ON, PV_CTL3_A, PV_CTL3_B), ctlActive(PV_CTL4_ON, PV_CTL4_A, PV_CTL4_B)};
// Testo per la schermata CONTROLLER ASSIGN: pin usati, oppure il motivo per cui il controller non e' attivo. Restituisce true se e' attivo.
static bool ctlInfo(int i, char* out, size_t n) {
  if (i < 0 || i >= CTL_N) { snprintf(out, n, "-"); return false; }
  if (!ctlWanted[i]) { snprintf(out, n, "OFF IN FIRMWARE"); return false; }
  if (isI2cPin(ctlPinA[i]) || isI2cPin(ctlPinB[i])) { snprintf(out, n, "BLOCKED: GPIO%d/%d = I2C BUS", ctlPinA[i], ctlPinB[i]); return false; }
  if (!pinsOk(ctlPinA[i], ctlPinB[i])) { snprintf(out, n, "PINS NOT VALID"); return false; }
  snprintf(out, n, "GPIO %d / %d", ctlPinA[i], ctlPinB[i]);
  return true;
}
// Pin dell'ingresso MIDI DIN: -1 (spento) se un controller attivo usa lo stesso pin, altrimenti PV_PIN_MIDI_RX
static int midiRxPin() {
  for (int i = 0; i < CTL_N; ++i) if (ctlOn[i] && (ctlPinA[i] == PV_PIN_MIDI_RX || ctlPinB[i] == PV_PIN_MIDI_RX)) return -1;
  return PV_PIN_MIDI_RX;
}
#endif

#if PV_CTL_MATRIX
// Recupero dei passaggi ambigui (matrice): quando un altro encoder e' in "00" (entrambi i contatti chiusi), l'encoder letto vede "00" in tutti i suoi stati diversi da "11":
// per quel breve tratto non si sa dove sia. Quando la lettura torna chiara si conosce lo stato di partenza X e quello di arrivo Y; il moto meccanico e' continuo, quindi si
// assume che abbia proseguito nel SENSO dell'ultimo passo valido e si contano i passi tra X e Y in quel senso (sono i 4 stati in ordine: 11, 01, 00, 10). Se il senso non
// e' noto, o X e Y coincidono, non si conta niente e si riparte da Y (si perde un po' di movimento ma non si conta mai un passo a caso).
static inline int stepDelta(uint8_t from, uint8_t to) {                                 // stessa tabella del decodificatore: +1 = un passo in senso orario
  static const int8_t T[16] = {0, -1, 1, 0,   1, 0, 0, -1,   -1, 0, 0, 1,   0, 1, -1, 0};
  return T[((from & 3) << 2) | (to & 3)];
}
static const uint8_t CW_IDX[4] = {2, 1, 3, 0};                                          // posizione di ogni stato (00, 01, 10, 11) nell'ordine 11, 01, 00, 10
static bool mxAmb[CTL_N] = {false, false, false, false};                                // letture saltate dall'ultimo cambio di stato valido
static uint8_t mxAmbAge[CTL_N] = {0, 0, 0, 0};
static int8_t mxDir[CTL_N] = {0, 0, 0, 0};                                              // senso dell'ultimo passo valido (+1 / -1, 0 = non noto)
#endif

static pve::Decoder dec;
static pve::Sampler smp;
static pve::Decoder cdec[CTL_N];
static pve::Sampler csmp[CTL_N];
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static volatile bool enabled = true;
static volatile uint32_t isrCount = 0;
static esp_timer_handle_t timer = nullptr;

static inline uint8_t readAB() {
  return (uint8_t)((gpio_get_level((gpio_num_t)PV_PIN_ENC_A) << 1) | gpio_get_level((gpio_num_t)PV_PIN_ENC_B));
}

#if PV_CTL_MATRIX
// Prepara i pin della matrice: A e B in ingresso con pull-up; i comuni in ingresso SENZA pull (alta impedenza: nessun comune e' mai a livello alto, solo a massa o scollegato)
static void mxInit() {
  bool any = false; for (int i = 0; i < CTL_N; ++i) if (ctlOn[i]) any = true;
  if (!any) return;                                                                      // nessun controller attivo (o pin non validi, es. I2C): non si tocca nessun pin
  pinMode(PV_CTLM_A, INPUT_PULLUP); pinMode(PV_CTLM_B, INPUT_PULLUP);
  gpio_set_pull_mode((gpio_num_t)PV_CTLM_A, GPIO_PULLUP_ONLY); gpio_set_pull_mode((gpio_num_t)PV_CTLM_B, GPIO_PULLUP_ONLY);
  for (int i = 0; i < CTL_N; ++i) if (ctlOn[i]) { pinMode(mxCom[i], INPUT); gpio_set_pull_mode((gpio_num_t)mxCom[i], GPIO_FLOATING); }
}
// Una scansione completa: legge i 4 encoder uno dopo l'altro (r[i] = (A << 1) | B; 0xFF se il controller non e' attivo). Per ognuno: si portano A e B a livello alto per un
// istante (cosi' una linea con il contatto aperto e' alta subito, senza aspettare il pull-up debole), si porta a massa il SUO comune, si legge, lo si rilascia.
static void mxScan(uint8_t* r) {
  const gpio_num_t a = (gpio_num_t)PV_CTLM_A, b = (gpio_num_t)PV_CTLM_B;
  for (int i = 0; i < CTL_N; ++i) {
    if (!ctlOn[i]) { r[i] = 0xFF; continue; }
    const gpio_num_t com = (gpio_num_t)mxCom[i];
    gpio_set_level(a, 1); gpio_set_level(b, 1);
    gpio_set_direction(a, GPIO_MODE_OUTPUT); gpio_set_direction(b, GPIO_MODE_OUTPUT);
    esp_rom_delay_us(PV_CTLM_PRECHARGE_US);
    gpio_set_direction(a, GPIO_MODE_INPUT); gpio_set_direction(b, GPIO_MODE_INPUT);
    gpio_set_level(com, 0); gpio_set_direction(com, GPIO_MODE_OUTPUT);              // si seleziona l'encoder: il suo comune a massa
    esp_rom_delay_us(PV_CTLM_SETTLE_US);
    r[i] = (uint8_t)((gpio_get_level(a) << 1) | gpio_get_level(b));
    gpio_set_direction(com, GPIO_MODE_INPUT);                                        // e lo si rilascia
  }
}
#else
static inline uint8_t readCtl(int i) {
  return (uint8_t)((gpio_get_level((gpio_num_t)ctlPinA[i]) << 1) | gpio_get_level((gpio_num_t)ctlPinB[i]));
}
#endif

// Diagnostica dei controller: ultimo livello grezzo (A nel bit 1, B nel bit 0; a riposo 3 = 11) e quante volte e' cambiato. La schermata SYSTEM li mostra: se girando un encoder i
// conteggi non salgono, il segnale non arriva al pin (cablaggio, massa, pin sbagliato); se salgono ma il pannello non reagisce, il problema e' piu' in la'.
static uint8_t rawLast[CTL_N] = {3, 3, 3, 3};
static volatile uint32_t rawCnt[CTL_N] = {0, 0, 0, 0};
static inline void countRaw(int i, uint8_t v) { if (v != rawLast[i]) { rawLast[i] = v; rawCnt[i] = rawCnt[i] + 1; } }
static uint8_t ctlRaw(int i) { return (i >= 0 && i < CTL_N && ctlOn[i]) ? rawLast[i] : (uint8_t)0xFF; }      // 0xFF = controller spento
static uint32_t ctlEdges(int i) { return (i >= 0 && i < CTL_N) ? rawCnt[i] : 0; }
static uint8_t masterRaw() { return readAB(); }                                                              // livello grezzo dell'encoder master adesso

#if PV_ENC_USE_ISR
static void IRAM_ATTR encIsr() {
  ++isrCount;
  portENTER_CRITICAL_ISR(&mux);
  dec.update(readAB());
  portEXIT_CRITICAL_ISR(&mux);
}
#else
static void encTick(void*) {                      // ogni PV_ENC_SAMPLE_US, nel task esp_timer (core 0)
  portENTER_CRITICAL(&mux);
  smp.sample(readAB());
  portEXIT_CRITICAL(&mux);
#if PV_CTL_MATRIX
  uint8_t r[CTL_N]; mxScan(r);                                                          // (fuori dalla sezione critica: dura qualche decina di microsecondi)
  for (int i = 0; i < CTL_N; ++i) if (r[i] != 0xFF) countRaw(i, r[i]);
  int zeros = 0; for (int i = 0; i < CTL_N; ++i) if (r[i] == 0) ++zeros;               // "00" = entrambi i contatti chiusi
  portENTER_CRITICAL(&mux);
  for (int i = 0; i < CTL_N; ++i) {
    if (!ctlOn[i]) continue;
    if (zeros >= 2 && r[i] == 0) { mxAmb[i] = true; mxAmbAge[i] = 0; continue; }        // due o piu' encoder in "00": letture ambigue (un contatto chiuso si vede anche negli altri), si saltano
    const uint8_t before = csmp[i].stable;
    csmp[i].sample(r[i]);                                                               // stesso campionamento e antirimbalzo degli altri encoder
    if (csmp[i].stable != before) {                                                     // cambio di stato valido
      const int d = stepDelta(before, csmp[i].stable);                                  // quanto ha contato il decodificatore (+1, -1 o 0)
      if (mxAmb[i]) {                                                                   // ...ma dopo letture saltate: si ricostruisce il movimento
        cdec[i].acc -= d;
        int n = 0;
        if (mxDir[i] != 0) {
          const int f = ((int)CW_IDX[csmp[i].stable & 3] - (int)CW_IDX[before & 3] + 4) % 4;   // passi in avanti da X a Y
          n = mxDir[i] > 0 ? f : -((4 - f) % 4);
        } else if (before == 1 && csmp[i].stable == 2) n = 2;                           // senso non noto: 01 <-> 10 puo' essere passato solo per 00
        else if (before == 2 && csmp[i].stable == 1) n = -2;
        cdec[i].acc += n;
        if (n != 0) mxDir[i] = n > 0 ? 1 : -1;
      } else if (d != 0) mxDir[i] = d > 0 ? 1 : -1;                                     // passo normale: si ricorda il senso
      mxAmb[i] = false;
    } else if (mxAmb[i] && ++mxAmbAge[i] > 80) mxAmb[i] = false;                        // dopo 40 ms senza cambi l'ambiguita' e' passata
    if (csmp[i].stable == 3) mxAmb[i] = false;                                          // a riposo (11) lo stato e' certo: l'ambiguita' finisce subito
  }
  portEXIT_CRITICAL(&mux);
#else
  portENTER_CRITICAL(&mux);
  for (int i = 0; i < CTL_N; ++i) if (ctlOn[i]) { const uint8_t v = readCtl(i); countRaw(i, v); csmp[i].sample(v); }      // i controller aggiuntivi: stesso campionamento e antirimbalzo
  portEXIT_CRITICAL(&mux);
#endif
}
#endif

static void begin() {
  pinMode(PV_PIN_ENC_A, INPUT_PULLUP);
  pinMode(PV_PIN_ENC_B, INPUT_PULLUP);
  pinMode(PV_PIN_ENC_SW, INPUT_PULLUP);
  dec.acc = 0;
#if PV_CTL_MATRIX
  mxInit();
  uint8_t r0[CTL_N]; mxScan(r0);
  for (int i = 0; i < CTL_N; ++i) {
    char info[48]; const bool on = ctlInfo(i, info, sizeof info);
    if (on) { csmp[i].dec = &cdec[i]; csmp[i].reset(r0[i] == 0 ? 3 : r0[i]); }                  // (se all'avvio legge "00" si parte da "11": a riposo i contatti sono aperti)
    Serial.printf("Controller %d: %s%s\n", i + 1, info, on ? "" : " (spento)");
  }
#else
  for (int i = 0; i < CTL_N; ++i) {
    char info[40]; const bool on = ctlInfo(i, info, sizeof info);
    if (on) { pinMode(ctlPinA[i], INPUT_PULLUP); pinMode(ctlPinB[i], INPUT_PULLUP); csmp[i].dec = &cdec[i]; csmp[i].reset(readCtl(i)); }
    Serial.printf("Controller %d: %s%s\n", i + 1, info, on ? "" : " (spento)");
  }
#endif
  if (midiRxPin() != PV_PIN_MIDI_RX) Serial.printf("MIDI DIN (GPIO%d) spento: il pin e' di un controller\n", PV_PIN_MIDI_RX);
#if PV_ENC_USE_ISR
  dec.prev = readAB();
  attachInterrupt(PV_PIN_ENC_A, encIsr, CHANGE);
  attachInterrupt(PV_PIN_ENC_B, encIsr, CHANGE);
#else
  smp.dec = &dec;
  smp.reset(readAB());
  esp_timer_create_args_t args = {};
  args.callback = encTick;
  args.name = "encoder";
  args.dispatch_method = ESP_TIMER_TASK;
  if (esp_timer_create(&args, &timer) == ESP_OK) esp_timer_start_periodic(timer, PV_ENC_SAMPLE_US);
#endif
  Serial.printf("Encoder: A=%d B=%d SW=%d (%s)\n", PV_PIN_ENC_A, PV_PIN_ENC_B, PV_PIN_ENC_SW, PV_ENC_USE_ISR ? "interrupt" : "campionamento");
}

// Per la diagnostica: spegne del tutto la lettura dell'encoder (nessun campione, nessun interrupt) o la riaccende
static void setEnabled(bool on) {
  if (on == enabled) return;
  enabled = on;
#if PV_ENC_USE_ISR
  if (on) { dec.prev = readAB(); attachInterrupt(PV_PIN_ENC_A, encIsr, CHANGE); attachInterrupt(PV_PIN_ENC_B, encIsr, CHANGE); }
  else { detachInterrupt(PV_PIN_ENC_A); detachInterrupt(PV_PIN_ENC_B); }
#else
  if (!timer) return;
  if (on) { portENTER_CRITICAL(&mux); smp.reset(readAB()); portEXIT_CRITICAL(&mux); esp_timer_start_periodic(timer, PV_ENC_SAMPLE_US); }
  else esp_timer_stop(timer);
#endif
}

// Transizioni grezze viste dall'encoder (rimbalzi e disturbi compresi): per diagnosi, un encoder pulito ne fa 4 per scatto
static uint32_t rawEdges() {
#if PV_ENC_USE_ISR
  return isrCount;
#else
  return smp.rawEdges;
#endif
}

// Scatti completi dall'ultima chiamata (+ = senso orario)
static int takeDetents() {
  portENTER_CRITICAL(&mux);
  int d = dec.takeDetents();
  portEXIT_CRITICAL(&mux);
  return PV_ENC_REVERSE ? -d : d;
}

// Scatti completi del controller i dall'ultima chiamata (+ = senso orario)
static int takeCtlDetents(int i) {
  if (i < 0 || i >= CTL_N || !ctlOn[i]) return 0;
  portENTER_CRITICAL(&mux);
  int d = cdec[i].takeDetents();
  portEXIT_CRITICAL(&mux);
  return ctlRev[i] ? -d : d;
}

// Pulsante con antirimbalzo di 20 ms; true = premuto
static bool buttonDown(uint32_t now) {
  static bool stable = false, last = false;
  static uint32_t tChange = 0;
  bool raw = digitalRead(PV_PIN_ENC_SW) == LOW;
  if (raw != last) { last = raw; tChange = now; }
  if (now - tChange >= 20) stable = raw;
  return stable;
}

}  // namespace pvi

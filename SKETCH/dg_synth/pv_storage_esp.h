// pv_storage_esp.h - Memorizzazione di preset e ultimo suono nella flash della scheda (LittleFS).
// I preset di FABBRICA (slot 1..99) stanno nel firmware (pv_factory.h) e si leggono da li' quando lo slot non ha un file: all'avvio non si scrive piu' nulla in flash
// (prima si scrivevano 99 file di seguito: sulla scheda faceva scattare il watchdog, faceva lampeggiare lo schermo e, se interrotto, lasciava una memoria a meta').
// Un preset salvato dall'utente e' un file e ha la precedenza. FACTORY RESET cancella tutti i file: tornano i preset di fabbrica.
// Usa la partizione dati del Partition Scheme scelto (con "Huge APP (3MB No OTA/1MB SPIFFS)" ci sono 1 MB liberi:
// bastano per migliaia di preset da circa 170 byte). Un file per preset: /p01.bin ... /p99.bin, piu' /last.bin.
// Se un file e' danneggiato (es. spegnimento durante la scrittura) la firma/checksum lo fa scartare.
#pragma once
#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <esp_partition.h>
#include "pv_preset.h"
#include "pv_factory.h"
#include "pv_factory_p5.h"

// Ogni modello di synth (SETTINGS -> SYNTH MODEL) ha la sua memoria: DG-SYNTH = /p01.bin.. e /last.bin (come sempre), PROPHET-5 = /m1p01.bin.. e /m1last.bin,
// con i suoi preset di fabbrica (pv_factory_p5.h). FACTORY RESET formatta tutto: tornano i preset di fabbrica di tutti i modelli.
struct FsStore : public pvp::Store {
  bool ok = false;
  int bank = 0;
  void setBank(int b) override { bank = (b >= 0 && b < 10) ? b : 0; }
  void slotPath(char* out, size_t n, int slot) const { if (bank) snprintf(out, n, "/m%dp%02d.bin", bank, slot); else snprintf(out, n, "/p%02d.bin", slot); }
  const char* lastPath() const { static char b[16]; if (bank) { snprintf(b, sizeof b, "/m%dlast.bin", bank); return b; } return "/last.bin"; }

  bool begin() {
    ok = LittleFS.begin(true);          // true = formatta al primo avvio se la partizione e' vuota
    Serial.printf("Flash: LittleFS %s\n", ok ? "ok" : "NON disponibile (controlla Strumenti -> Partition Scheme)");
    return ok;
  }
  // I preset si leggono sempre (quelli di fabbrica dal firmware); salvare funziona solo se la memoria e' montata (ok)
  bool available() override { return true; }
  bool canWrite() const { return ok; }

  bool read(int slot, pvp::Preset& p) override {
    char path[16];
    slotPath(path, sizeof path, slot);
    int s;
    if (readFile(path, p, s)) return true;                    // salvato dall'utente
    return bank == 1 ? pvf5::lookup(slot, p) : (bank == 0 ? pvf::lookup(slot, p) : false);   // altrimenti quello di fabbrica del modello
  }
  bool write(int slot, const pvp::Preset& p) override {
    char path[16];
    slotPath(path, sizeof path, slot);
    return writeFile(path, p, slot);
  }
  bool hasMarker(int id) override {
    char path[20];
    snprintf(path, sizeof path, "/mk%03d.bin", id);
    return ok && LittleFS.exists(path);
  }
  bool setMarker(int id) override {
    if (!ok) return false;
    char path[20];
    snprintf(path, sizeof path, "/mk%03d.bin", id);
    File f = LittleFS.open(path, "w");
    if (!f) return false;
    const uint8_t one = 1;
    const size_t n = f.write(&one, 1);
    f.close();
    return n == 1;
  }
  // Cancella tutto cio' che e' salvato (preset dell'utente e ultimo suono): restano quelli di fabbrica, che stanno nel firmware. E' una sola formattazione della partizione
  // (non 99 scritture): dura qualche secondo e il watchdog dei due core si sospende per quel tempo (come fa il core Arduino per format()).
  bool factoryReset() {
    if (!ok) return false;
    const bool w0 = disableCore0WDT(), w1 = disableCore1WDT();
    const bool f = LittleFS.format();
    if (w1) enableCore1WDT();
    if (w0) enableCore0WDT();
    ok = LittleFS.begin(true);                                // dopo la formattazione si rimonta (se e' gia' montata non fa niente)
    return f && ok;
  }
  bool readLast(pvp::Preset& p, int& slot) override { return readFile(lastPath(), p, slot); }
  bool writeLast(const pvp::Preset& p, int slot) override { return writeFile(lastPath(), p, slot); }

 private:
  bool readFile(const char* path, pvp::Preset& p, int& slot) {
    if (!ok) return false;
    File f = LittleFS.open(path, "r");
    if (!f) return false;
    uint8_t buf[pvp::MAX_BLOB];
    size_t n = f.read(buf, sizeof buf);
    f.close();
    return pvp::unpack(buf, n, p, slot);
  }
  bool writeFile(const char* path, const pvp::Preset& p, int slot) {
    if (!ok) return false;
    uint8_t buf[pvp::MAX_BLOB];
    size_t len = pvp::pack(p, slot, buf);
    File f = LittleFS.open(path, "w");
    if (!f) return false;
    size_t n = f.write(buf, len);
    f.close();
    return n == len;
  }
};

// ---- NUMERO DI FORMATTAZIONE DELLA MEMORIA DEI PRESET ----
// Il numero PV_STORAGE_FORMAT_ID (in cima allo sketch) e' scritto anche nella flash (NVS). Se all'avvio i due numeri sono diversi la partizione dei preset
// viene invalidata: al mount successivo LittleFS la formatta da capo e i 99 preset di fabbrica vengono riscritti. Cosi' una scheda con dati vecchi o
// danneggiati si "azzera" cambiando il numero e ricaricando lo sketch. Il WiFi (che sta nella NVS) non si tocca. Va chiamata PRIMA di FsStore::begin().
// Il numero scritto nella flash prima di aver cancellato niente non c'e' mai: se la cancellazione viene interrotta si ripete all'avvio dopo.
static bool storageInvalidate() {
  const esp_partition_t* part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "spiffs");     // e' la partizione che usa LittleFS
  if (!part) part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
  if (!part) { Serial.println("Memoria preset: nessuna partizione dati (controlla Strumenti -> Partition Scheme)"); return false; }
  const size_t CH = 64 * 1024, TOTAL = part->size < 256 * 1024 ? part->size : 256 * 1024;      // il superblocco sta all'inizio: basta cancellare i primi 256 KB
  for (size_t off = 0; off < TOTAL; off += CH) {                                                  // a pezzi da 64 KB, con una pausa: gli altri task e il watchdog respirano
    const size_t len = (TOTAL - off) < CH ? (TOTAL - off) : CH;
    if (esp_partition_erase_range(part, off, len) != ESP_OK) { Serial.println("Memoria preset: cancellazione fallita"); return false; }
    delay(1);
  }
  return true;
}
// wipeNow = forza la cancellazione (reti di sicurezza dell'avvio). Restituisce true se la memoria e' stata cancellata.
static bool storageFormatGuard(uint32_t wantedId, bool wipeNow = false) {
  uint32_t stored = 0;
  { Preferences p; if (p.begin("dgstore", true)) { stored = p.getUInt("fmtid", 0); p.end(); } }       // assente = 0: le schede gia' in uso restano come sono se il numero e' 0
  if (!wipeNow && stored == wantedId) return false;
  Serial.printf("Memoria preset: %s (numero nella flash %u, nello sketch %u): la cancello\n", wipeNow ? "cancellazione automatica dopo crash ripetuti" : "numero di formattazione cambiato", (unsigned)stored, (unsigned)wantedId);
  if (!storageInvalidate()) return false;
  { Preferences p; if (p.begin("dgstore", false)) { p.putUInt("fmtid", wantedId); p.end(); } }
  Serial.println("Memoria preset: cancellata, si rifa al prossimo mount");
  return true;
}
static uint32_t storageStoredId() { Preferences p; uint32_t v = 0; if (p.begin("dgstore", true)) { v = p.getUInt("fmtid", 0); p.end(); } return v; }

// ---- ID DELLA SCHEDA (00-99), permanente: NVS, spazio "dgdev", chiave "id". Non si cancella ne' con il numero di formattazione dei preset ne' con RESET WIFI. ----
static int deviceIdLoad() {
  uint8_t v = 0;
  { Preferences p; if (p.begin("dgdev", true)) { v = p.getUChar("id", 0); p.end(); } }
  return v > 99 ? 99 : (int)v;                                 // un valore rovinato non fa danni
}
static bool deviceIdSave(int id) {
  if (id < 0 || id > 99) return false;
  Preferences p;
  if (!p.begin("dgdev", false)) return false;
  const size_t n = p.putUChar("id", (uint8_t)id);
  p.end();
  return n == 1;
}

// ---- ASSEGNAZIONE DEI CONTROLLER (4 encoder aggiuntivi): dati di SISTEMA, non dei preset. NVS, spazio "dgctl", chiave "as2" = 4 x int16 (id del parametro, -1 = nessuno) ----
// Ordine dei controller: 1 = GPIO 29/30, 2 = 34/32, 3 = 52/35, 4 = 26/27 (prima 7/8). La chiave "as" (vecchio ordine: 1 = 29/30, 2 = 7/8, 3 = 34/32, 4 = 52/35) si legge una volta sola
// e si riordina, cosi' ogni encoder fisico continua a controllare lo stesso parametro.
enum { CTL_DEFAULT = 0, CTL_LOADED = 1, CTL_MIGRATED = 2 };
static int ctlAssignLoad(int16_t out[4], const int16_t defaults[4]) {          // CTL_DEFAULT = niente nella flash (valori predefiniti), CTL_LOADED, CTL_MIGRATED = letto dal vecchio ordine (va salvato)
  Preferences p;
  if (p.begin("dgctl", true)) {
    if (p.getBytesLength("as2") == 4 * sizeof(int16_t)) { p.getBytes("as2", out, 4 * sizeof(int16_t)); p.end(); return CTL_LOADED; }
    if (p.getBytesLength("as") == 4 * sizeof(int16_t)) {
      int16_t o[4]; p.getBytes("as", o, sizeof o); p.end();
      out[0] = o[0]; out[1] = o[2]; out[2] = o[3]; out[3] = o[1];
      return CTL_MIGRATED;
    }
    p.end();
  }
  memcpy(out, defaults, 4 * sizeof(int16_t));
  return CTL_DEFAULT;
}
// ---- STILE DEL VU METER (0 = a lancetta, 1 = LED): dato di SISTEMA, NVS, spazio "dgctl", chiave "mtr" ----
static int meterStyleLoad() {
  uint8_t v = 0;
  { Preferences p; if (p.begin("dgctl", true)) { v = p.getUChar("mtr", 0); p.end(); } }
  return v ? 1 : 0;
}
static bool meterStyleSave(int s) {
  Preferences p;
  if (!p.begin("dgctl", false)) return false;
  const size_t n = p.putUChar("mtr", s ? 1 : 0);
  p.end();
  return n == 1;
}
// ---- TOUCH KNOBS (le manopole si muovono anche col dito): dato di SISTEMA, NVS, spazio "dgctl", chiave "tk". Di partenza spento ----
static bool touchKnobsLoad() {
  uint8_t v = 0;
  { Preferences p; if (p.begin("dgctl", true)) { v = p.getUChar("tk", 0); p.end(); } }
  return v != 0;
}
static bool touchKnobsSave(bool on) {
  Preferences p;
  if (!p.begin("dgctl", false)) return false;
  const size_t n = p.putUChar("tk", on ? 1 : 0);
  p.end();
  return n == 1;
}
// ---- LINGUA del menu SETTINGS (0 = inglese, 1 = italiano): dato di SISTEMA, NVS, spazio "dgctl", chiave "lng". Di partenza inglese ----
static bool languageLoad() {
  uint8_t v = 0;
  { Preferences p; if (p.begin("dgctl", true)) { v = p.getUChar("lng", 0); p.end(); } }
  return v != 0;
}
static bool languageSave(bool it) {
  Preferences p;
  if (!p.begin("dgctl", false)) return false;
  const size_t n = p.putUChar("lng", it ? 1 : 0);
  p.end();
  return n == 1;
}
// ---- MODELLO DI SYNTH (SETTINGS -> SYNTH MODEL: 0 = DG-SYNTH, 1 = PROPHET-5): dato di SISTEMA, NVS, spazio "dgctl", chiave "mdl". Di partenza DG-SYNTH ----
static int synthModelLoad() {
  uint8_t v = 0;
  { Preferences p; if (p.begin("dgctl", true)) { v = p.getUChar("mdl", 0); p.end(); } }
  return v;
}
static bool synthModelSave(int m) {
  Preferences p;
  if (!p.begin("dgctl", false)) return false;
  const size_t n = p.putUChar("mdl", (uint8_t)m);
  p.end();
  return n == 1;
}
// ---- DRUM STATION (pattern, BPM, swing, mute...): dato di SISTEMA, NVS, spazio "dgdrum", chiave "st". Il contenuto lo interpreta pv_drumst.h ----
static size_t drumStoreLoad(void* out, size_t cap) {          // byte letti (0 = niente nella flash)
  size_t n = 0;
  Preferences p;
  if (p.begin("dgdrum", true)) { const size_t len = p.getBytesLength("st"); if (len > 0 && len <= cap) n = p.getBytes("st", out, len); p.end(); }
  return n;
}
static bool drumStoreSave(const void* data, size_t n) {
  Preferences p;
  if (!p.begin("dgdrum", false)) return false;
  const size_t w = p.putBytes("st", data, n);
  p.end();
  return w == n;
}
static bool ctlAssignSave(const int16_t a[4]) {
  Preferences p;
  if (!p.begin("dgctl", false)) return false;
  const size_t n = p.putBytes("as2", a, 4 * sizeof(int16_t));
  p.end();
  return n == 4 * sizeof(int16_t);
}

// pv_sd_esp.h - MicroSD della scheda e lavori che la usano: elenco dei file MIDI, caricamento in memoria, esportazione della sequenza (MID, WAV, CSV, SYX).
//
// Tutto gira in un task proprio, a bassa priorita', sul core 0: l'interfaccia chiede e guarda l'esito, l'audio (core 1) non aspetta mai la scheda.
//
// CONVIVENZA CON IL WIFI. Il controller SDMMC e' uno solo: la SD sta sullo slot 0 (pin fissi 39..44, LDO interno canale 4, come in Galagone) e il modulo C6 (ESP-Hosted) sullo slot 1.
//  - Ordine: prima ESP-Hosted e WiFi, poi il mount: e' l'ordine dell'esempio Espressif host_sdcard_with_hosted. Se il C6 non parte, dopo PV_SD_WAIT_MS si monta lo stesso.
//  - sdmmc_host_init su un controller gia' avviato torna OK senza fare niente (verificato sul binario del core 3.3.8), quindi il mount non disturba il C6.
//  - Smontare (o un mount fallito) chiama sdmmc_host_deinit_slot, che chiude solo lo slot 0. Invece spegnere la radio (WiFi.mode(WIFI_OFF)) chiama sdmmc_host_deinit, che spegne TUTTO il
//    controller: per questo il riavvio della radio in pv_web.h passa da suspend()/resume().
//  - NON si usa la libreria Arduino SD_MMC: con la variante esp32p4 pilota anche il GPIO45 come alimentazione, e su questa scheda non serve.
#pragma once
#include <Arduino.h>
#include <dirent.h>
#include <errno.h>
#include <new>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/unistd.h>
#include "esp_heap_caps.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "driver/sdmmc_host.h"
#include "sd_pwr_ctrl_by_on_chip_ldo.h"
#include "pv_board.h"
#include "pv_dsp.h"
#include "pv_fx.h"
#include "pv_seq.h"
#include "pv_preset.h"
#include "pv_midifile.h"
#include "pv_player.h"

namespace pvsd {

#define PV_SD_ROOT "/sdcard"
#ifndef PV_SD_WAIT_MS
#define PV_SD_WAIT_MS 25000
#endif
static const size_t MAX_MIDI_FILE = 16u * 1024u * 1024u;
static const int MAX_ENTRIES = 256, LDO_CHAN = 4, RENDER_BLOCK = 64;

static sdmmc_card_t* gCard = nullptr;
static sd_pwr_ctrl_handle_t gPwr = nullptr;
static volatile int gState = pvplay::SD_OFF;
static volatile bool gHostReady = false, gStarted = false, gRetry = false;
static volatile bool gReqSuspend = false, gSuspended = false;
static volatile bool gDirty = false;

// ---- elenco ----
static pvplay::Entry* gEntries = nullptr;
static volatile int gEntryN = 0;
static volatile bool gListBusy = false, gListReq = false;
static volatile uint32_t gListGen = 0;
static char gListPath[200];

// ---- caricamento ----
static char gLoadPath[340];
static volatile bool gLoadReq = false, gLoadBusy = false, gLoadDone = false;
static int gLoadResult = 0;
static pvmf::Song gLoaded;

// ---- esportazione ----
struct ExportJob {
  pvmf::SeqSnap seq;
  int mask, loops, sampleRate, maxVoices, slot;
  bool fxOk;
  float v[pv::P_COUNT];
  pvp::Preset preset;
};
static ExportJob* gJob = nullptr;                            // sta in PSRAM, si crea alla prima esportazione
static volatile bool gExportReq = false, gExportBusy = false;
static char gStatus[80] = "";
static void setStatus(const char* s) { char t[sizeof gStatus]; strncpy(t, s, sizeof t - 1); t[sizeof t - 1] = 0; memcpy(gStatus, t, sizeof gStatus); }

static void* psAlloc(size_t n) { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM); }
static void psFree(void* p) { heap_caps_free(p); }
static void pump() { vTaskDelay(1); }
static inline void markDirty() { gDirty = true; }
static inline bool ready() { return gCard != nullptr && gState == pvplay::SD_OK; }

// ---- mount (stessi tre tentativi di Galagone) ----
static bool tryMount(int width, int freqKhz) {
  esp_vfs_fat_sdmmc_mount_config_t mcfg = {};
  mcfg.format_if_mount_failed = false;
  mcfg.max_files = 6;
  mcfg.allocation_unit_size = 16 * 1024;
  sdmmc_host_t host = SDMMC_HOST_DEFAULT();                  // init = sdmmc_host_init (su controller gia' avviato non fa niente), deinit_p = sdmmc_host_deinit_slot (solo questo slot)
  host.slot = SDMMC_HOST_SLOT_0;
  host.max_freq_khz = freqKhz;
  host.pwr_ctrl_handle = gPwr;
  sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
  slot.width = width;
  slot.cd = SDMMC_SLOT_NO_CD;
  slot.wp = SDMMC_SLOT_NO_WP;
  return esp_vfs_fat_sdmmc_mount(PV_SD_ROOT, &host, &slot, &mcfg, &gCard) == ESP_OK;
}
static void mountNow() {
  if (gCard) { gState = pvplay::SD_OK; return; }
  if (!gPwr) {
    sd_pwr_ctrl_ldo_config_t ldo = {};
    ldo.ldo_chan_id = LDO_CHAN;
    if (sd_pwr_ctrl_new_on_chip_ldo(&ldo, &gPwr) != ESP_OK) { gPwr = nullptr; gState = pvplay::SD_NONE; Serial.println("SD: LDO non disponibile"); return; }
  }
  if (tryMount(4, 40000) || tryMount(4, 20000) || tryMount(1, 20000)) {
    mkdir(PV_SD_ROOT "/midi", 0775);
    mkdir(PV_SD_ROOT "/export", 0775);
    Serial.printf("SD: montata, %u MHz, %d bit\n", (unsigned)(gCard->real_freq_khz / 1000), (int)gCard->log_bus_width == 2 ? 4 : 1);
    gState = pvplay::SD_OK;
  } else {
    gCard = nullptr;
    gState = pvplay::SD_NONE;
    Serial.println("SD: nessuna scheda");
  }
}
static void unmountNow() {
  if (!gCard) return;
  esp_vfs_fat_sdcard_unmount(PV_SD_ROOT, gCard);
  gCard = nullptr;
  gState = pvplay::SD_WAIT;
}

// ---- elenco di una cartella: prima le cartelle, poi i file, in ordine alfabetico. Solo cartelle e file MIDI ----
static bool isMidiName(const char* n) {
  const char* e = strrchr(n, '.');
  return e && (!strcasecmp(e, ".mid") || !strcasecmp(e, ".midi") || !strcasecmp(e, ".kar") || !strcasecmp(e, ".rmi"));
}
static bool entryBefore(const pvplay::Entry& a, const pvplay::Entry& b) {
  if (!strcmp(a.name, "..")) return true;
  if (!strcmp(b.name, "..")) return false;
  if (a.dir != b.dir) return a.dir;
  return strcasecmp(a.name, b.name) < 0;
}
static void doList() {
  if (!gEntries) gEntries = (pvplay::Entry*)psAlloc(sizeof(pvplay::Entry) * MAX_ENTRIES);
  int n = 0;
  if (gEntries && ready()) {
    char p[sizeof gListPath + 16];
    snprintf(p, sizeof p, PV_SD_ROOT "%s", gListPath);
    if (strcmp(gListPath, "/")) { strcpy(gEntries[0].name, ".."); gEntries[0].dir = true; n = 1; }
    DIR* d = opendir(p);
    if (d) {
      struct dirent* e;
      while (n < MAX_ENTRIES && (e = readdir(d)) != nullptr) {
        if (e->d_name[0] == '.' || strlen(e->d_name) >= sizeof gEntries[0].name || !strcasecmp(e->d_name, "System Volume Information")) continue;
        const bool isDir = e->d_type == DT_DIR;
        if (!isDir && !isMidiName(e->d_name)) continue;
        pvplay::Entry it;
        strcpy(it.name, e->d_name); it.dir = isDir;
        int k = n;                                           // inserimento ordinato
        while (k > 0 && entryBefore(it, gEntries[k - 1])) { gEntries[k] = gEntries[k - 1]; --k; }
        gEntries[k] = it;
        ++n;
      }
      closedir(d);
    }
  }
  gEntryN = n;
  ++gListGen;
  gListBusy = gListReq;                                      // se nel frattempo e' arrivata un'altra richiesta l'elenco sta per cambiare di nuovo: non e' ancora leggibile
}

// ---- caricamento di un file MIDI: tutto in PSRAM, poi la SD non serve piu' ----
static void doLoad() {
  char path[sizeof gLoadPath + 16];
  snprintf(path, sizeof path, PV_SD_ROOT "%s", gLoadPath);
  pvmf::Song song;
  int result = 100;
  FILE* f = ready() ? fopen(path, "rb") : nullptr;
  if (f) {
    struct stat st;
    const size_t size = (stat(path, &st) == 0) ? (size_t)st.st_size : 0;
    if (size > MAX_MIDI_FILE) result = pvmf::PR_NO_MEMORY;
    else if (size > 0) {
      uint8_t* buf = (uint8_t*)psAlloc(size);
      if (!buf) result = pvmf::PR_NO_MEMORY;
      else {
        size_t got = 0;
        while (got < size) {
          const size_t want = size - got > 32768 ? 32768 : size - got;
          const size_t r = fread(buf + got, 1, want, f);
          if (r == 0) break;
          got += r;
        }
        if (got == size) result = pvmf::parse(buf, size, song, psAlloc, psFree, pump);
        psFree(buf);
      }
    }
    fclose(f);
  }
  while (gLoadDone) vTaskDelay(5);                           // il risultato precedente non e' ancora stato preso
  gLoaded = song;
  gLoadResult = result;
  gLoadDone = true;
  gLoadBusy = false;
}

// ---- esportazione ----
static bool writeAll(const char* path, const void* d, size_t n) {
  FILE* f = fopen(path, "wb");
  if (!f) return false;
  const bool ok = fwrite(d, 1, n, f) == n;
  const bool closed = fclose(f) == 0;
  if (!ok || !closed) { remove(path); return false; }
  return true;
}
// Il primo numero libero: tutti i formati di un'esportazione hanno lo stesso nome, SEQ_003.mid, SEQ_003.wav...
static int nextIndex() {
  static const char* const EXT[4] = {"mid", "wav", "csv", "syx"};
  for (int i = 1; i < 1000; ++i) {
    bool used = false;
    for (int e = 0; e < 4 && !used; ++e) {
      char p[64]; struct stat st;
      snprintf(p, sizeof p, PV_SD_ROOT "/export/SEQ_%03d.%s", i, EXT[e]);
      used = stat(p, &st) == 0;
    }
    if (!used) return i;
  }
  return -1;
}
// Rende il suono della sequenza in un file WAV: un secondo motore e una seconda catena di effetti con i parametri di adesso, guidati dallo stesso sequencer del pannello, con un orologio
// virtuale. Va circa a velocita' reale (un blocco per millisecondo) per lasciare memoria e cache al task audio, che intanto continua a suonare.
static bool renderWav(const ExportJob& j, const char* path) {
  pv::Engine* eng = (pv::Engine*)psAlloc(sizeof(pv::Engine));
  pvfx::Effects* fx = nullptr; float* fxMem = nullptr;
  int16_t* out = (int16_t*)psAlloc(4096 * 2 * sizeof(int16_t));
  FILE* f = nullptr;
  bool ok = false;
  if (!eng || !out) goto done;
  new (eng) pv::Engine();
  eng->init((float)j.sampleRate);
  eng->setMaxVoices(j.maxVoices);
  for (int i = 0; i < pv::P_COUNT; ++i) eng->setParam((pv::ParamId)i, j.v[i]);
  if (j.fxOk) {
    const size_t nf = pvfx::Effects::memoryFloats((float)j.sampleRate);
    fxMem = (float*)psAlloc(nf * sizeof(float));
    fx = (pvfx::Effects*)psAlloc(sizeof(pvfx::Effects));
    if (fx && fxMem) { new (fx) pvfx::Effects(); if (!fx->init((float)j.sampleRate, fxMem, nf)) { fx->~Effects(); psFree(fx); fx = nullptr; } }
    else if (fx) { psFree(fx); fx = nullptr; }
  }
  f = fopen(path, "wb");
  if (!f) goto done;
  {
    uint8_t hdr[44];
    pvmf::wavHeader(hdr, (uint32_t)j.sampleRate, 0);
    if (fwrite(hdr, 1, 44, f) != 44) goto done;
    static float buf[RENDER_BLOCK], fxL[RENDER_BLOCK], fxR[RENDER_BLOCK];
    pvs::Sequencer seq;
    seq.begin(eng);
    pvfx::FxParams fxp;
    fxp.fromNorms(j.v);
    const uint32_t seqMs = (uint32_t)j.loops * (uint32_t)j.seq.len * j.seq.stepMs;
    const uint32_t totalMs = seqMs + 8000;                   // al massimo 8 s di coda (rilascio, eco, riverbero)
    uint64_t blocks = 0; uint32_t quiet = 0, dataBytes = 0, fill = 0, lastPct = 200;
    bool stopped = false, writeOk = true;
    seq.start(0);
    for (;;) {
      const uint32_t ms = (uint32_t)(blocks * RENDER_BLOCK * 1000u / (uint32_t)j.sampleRate);
      if (!stopped && ms >= seqMs) { seq.stop(); stopped = true; }
      if (!stopped) seq.tick(ms);
      if (ms >= totalMs) break;
      if (stopped && quiet * RENDER_BLOCK > (uint32_t)j.sampleRate / 2u) break;   // mezzo secondo di silenzio vero: la coda e' finita
      eng->process(buf, RENDER_BLOCK);
      if (fx) fx->process(buf, fxL, fxR, RENDER_BLOCK, fxp);
      else for (int i = 0; i < RENDER_BLOCK; ++i) fxL[i] = fxR[i] = buf[i];
      float peak = 0.f;
      for (int i = 0; i < RENDER_BLOCK; ++i) {
        float l = fxL[i] * 32000.f, r = fxR[i] * 32000.f;
        const float al = l < 0 ? -l : l, ar = r < 0 ? -r : r;
        if (al > peak) peak = al;
        if (ar > peak) peak = ar;
        out[fill * 2] = (int16_t)(l > 32767.f ? 32767.f : (l < -32768.f ? -32768.f : l));
        out[fill * 2 + 1] = (int16_t)(r > 32767.f ? 32767.f : (r < -32768.f ? -32768.f : r));
        if (++fill == 4096) {
          if (fwrite(out, 1, 4096 * 4, f) != 4096 * 4) { writeOk = false; break; }
          dataBytes += 4096 * 4; fill = 0;
        }
      }
      if (!writeOk) break;
      quiet = peak < 16.f ? quiet + 1 : 0;
      ++blocks;
      const uint32_t pct = ms * 100u / totalMs;
      if (pct != lastPct && (pct % 5u) == 0) {
        lastPct = pct;
        char t[48]; snprintf(t, sizeof t, "WAV... %u%%", (unsigned)pct);
        setStatus(t);
      }
      vTaskDelay(1);
    }
    if (writeOk && fill) { if (fwrite(out, 1, fill * 4, f) != fill * 4) writeOk = false; else dataBytes += fill * 4; }
    if (writeOk) {
      pvmf::wavHeader(hdr, (uint32_t)j.sampleRate, dataBytes);
      writeOk = fseek(f, 0, SEEK_SET) == 0 && fwrite(hdr, 1, 44, f) == 44;
    }
    ok = writeOk;
  }
done:
  if (f) { if (fclose(f) != 0) ok = false; if (!ok) remove(path); }
  if (fx) { fx->~Effects(); psFree(fx); }
  if (fxMem) psFree(fxMem);
  if (eng) { eng->~Engine(); psFree(eng); }
  if (out) psFree(out);
  return ok;
}
static void doExport() {
  ExportJob& j = *gJob;
  bool ok = ready();
  int idx = -1;
  if (ok) { mkdir(PV_SD_ROOT "/export", 0775); idx = nextIndex(); ok = idx > 0; }
  if (!ok) { setStatus("EXPORT FAILED: SD"); gExportBusy = false; return; }
  uint8_t* scratch = (uint8_t*)psAlloc(pvmf::SMF_MAX > pvmf::CSV_MAX ? pvmf::SMF_MAX : pvmf::CSV_MAX);
  char path[64], done[40] = "";
  snprintf(j.seq.name, sizeof j.seq.name, "%s", j.preset.name);
  if (!scratch) ok = false;
  if (ok && (j.mask & pvplay::EXP_MID)) {
    snprintf(path, sizeof path, PV_SD_ROOT "/export/SEQ_%03d.mid", idx);
    if (writeAll(path, scratch, pvmf::writeSmf(j.seq, j.loops, scratch))) strcat(done, " MID"); else ok = false;
  }
  if (ok && (j.mask & pvplay::EXP_CSV)) {
    snprintf(path, sizeof path, PV_SD_ROOT "/export/SEQ_%03d.csv", idx);
    if (writeAll(path, scratch, pvmf::writeCsv(j.seq, j.loops, (char*)scratch))) strcat(done, " CSV"); else ok = false;
  }
  if (ok && (j.mask & pvplay::EXP_SYX)) {                    // tutto il suono del preset, sequenza compresa
    static uint8_t sx[pvp::SYSEX_MAX];
    const int n = pvp::sysexEncode(j.preset, j.slot, sx);
    snprintf(path, sizeof path, PV_SD_ROOT "/export/SEQ_%03d.syx", idx);
    if (writeAll(path, sx, (size_t)n)) strcat(done, " SYX"); else ok = false;
  }
  if (ok && (j.mask & pvplay::EXP_WAV)) {
    snprintf(path, sizeof path, PV_SD_ROOT "/export/SEQ_%03d.wav", idx);
    if (renderWav(j, path)) strcat(done, " WAV"); else ok = false;
  }
  if (scratch) psFree(scratch);
  char t[sizeof gStatus];
  if (ok) snprintf(t, sizeof t, "/export/SEQ_%03d:%s", idx, done);
  else snprintf(t, sizeof t, "EXPORT FAILED (%s)", done[0] ? done : "NOTHING SAVED");
  setStatus(t);
  markDirty();
  gExportBusy = false;
}

// ---- il task ----
static void task(void*) {
  const uint32_t t0 = millis();
  gState = pvplay::SD_WAIT;
  while (!gHostReady && millis() - t0 < PV_SD_WAIT_MS) vTaskDelay(pdMS_TO_TICKS(100));
  mountNow();
  for (;;) {
    if (gReqSuspend) {                                       // il riavvio della radio sta per spegnere il controller: la SD deve essere smontata
      unmountNow();
      gSuspended = true;
      while (gReqSuspend) vTaskDelay(pdMS_TO_TICKS(20));
      gSuspended = false;
      mountNow();
      markDirty();
      continue;
    }
    if (gRetry) { gRetry = false; if (!gCard) mountNow(); }
    if (gListReq) { gListReq = false; doList(); }
    if (gLoadReq) { gLoadReq = false; doLoad(); }
    if (gExportReq) { gExportReq = false; doExport(); }
    vTaskDelay(pdMS_TO_TICKS(15));
  }
}

// ---- comandi ----
static void begin() {
  if (gStarted) return;
  gStarted = true;
  gState = pvplay::SD_WAIT;
  xTaskCreatePinnedToCore(task, "sd", 12288, nullptr, 1, nullptr, 0);
}
static inline void hostReady() { gHostReady = true; }        // ESP-Hosted e' partito (o non partira'): si puo' montare
// Da chiamare prima di spegnere la radio. true = si puo' procedere (SD smontata o spenta); false = c'e' un lavoro in corso (una lunga esportazione): meglio non spegnere adesso
static bool suspend(uint32_t waitMs) {
  if (!gStarted) return true;
  gReqSuspend = true;
  const uint32_t t0 = millis();
  while (!gSuspended && millis() - t0 < waitMs) vTaskDelay(pdMS_TO_TICKS(20));
  if (gSuspended) return true;
  gReqSuspend = false;
  return false;
}
static void resume() { gReqSuspend = false; }

// ---- per la pagina del lettore ----
static int hState() { return gState; }
static void hRequestList(const char* path) {
  if (gState == pvplay::SD_NONE) gRetry = true;              // la scheda puo' essere stata inserita adesso
  gListBusy = true;
  strncpy(gListPath, path, sizeof gListPath - 1); gListPath[sizeof gListPath - 1] = 0;
  gListReq = true;
}
static bool hListBusy() { return gListBusy; }
static uint32_t hListGen() { return gListGen; }
static const pvplay::Entry* hListItems(int* n) { *n = gEntries ? gEntryN : 0; return gEntries; }
static bool hTakeDirty() { const bool d = gDirty; gDirty = false; return d; }
static bool hRequestLoad(const char* path) {
  if (gLoadBusy || !ready()) return false;
  gLoadBusy = true;
  strncpy(gLoadPath, path, sizeof gLoadPath - 1); gLoadPath[sizeof gLoadPath - 1] = 0;
  gLoadReq = true;
  return true;
}
static bool hLoadBusy() { return gLoadBusy; }
static int hTakeLoaded(pvmf::Song* s) {
  if (!gLoadDone) return -1;
  *s = gLoaded;
  const int r = gLoadResult;
  gLoadDone = false;
  return r;
}
static void hFreeSong(pvmf::Song* s) { if (s->ev) psFree(s->ev); s->ev = nullptr; }
static bool hExportBusy() { return gExportBusy; }
static const char* hExportStatus() { return gStatus; }
// Prepara e accoda un'esportazione. Chiamata dal task di controllo
static bool requestExport(const pvmf::SeqSnap& s, int mask, int loops, const float* v, const pvp::Preset& preset, int slot, int sampleRate, int maxVoices, bool fxOk) {
  if (gExportBusy || !ready()) return false;
  if (!gJob) gJob = (ExportJob*)psAlloc(sizeof(ExportJob));
  if (!gJob) return false;
  gExportBusy = true;
  gJob->seq = s; gJob->mask = mask; gJob->loops = loops; gJob->sampleRate = sampleRate; gJob->maxVoices = maxVoices; gJob->slot = slot; gJob->fxOk = fxOk;
  memcpy(gJob->v, v, sizeof gJob->v);
  gJob->preset = preset;
  setStatus("SAVING...");
  gExportReq = true;
  return true;
}

}  // namespace pvsd

// pv_device.h - Identita' della scheda: ID da 00 a 99, nome "DG-SYNTH.XX" (logica pura, si prova su PC).
//
// Piu' schede DG-SYNTH sullo stesso computer devono potersi distinguere. L'ID (00-99) sta in modo permanente nella flash (NVS, spazio "dgdev") e si cambia
// dal menu SETTINGS -> DEVICE ID. Da esso si ricavano:
//  - il nome che il computer vede: "DG-SYNTH.07", sia come nome del dispositivo USB sia come nome dell'interfaccia MIDI;
//  - il numero di serie USB, UNICO per ogni scheda (ID + indirizzo MAC del chip): Windows e macOS riconoscono ogni scheda per (VID, PID, numero di serie), quindi
//    con lo stesso numero di serie due schede si scambierebbero tra loro (impostazioni, nomi, driver); con il numero di serie diverso sono due dispositivi distinti
//    anche se avessero lo stesso ID. Cambiando l'ID cambia anche il numero di serie: il computer vede la scheda con il nome nuovo, subito;
//  - il nome sulla rete locale: "dgsynth-07" (mDNS: dgsynth-07.local), che non si scontra con quello delle altre schede.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>

namespace pvdev {

static const int MAX_ID = 99;
static inline int clampId(int v) { return v < 0 ? 0 : (v > MAX_ID ? MAX_ID : v); }

static inline void usbName(int id, char* out, size_t n) { snprintf(out, n, "DG-SYNTH.%02d", clampId(id)); }                       // "DG-SYNTH.07"
static inline void hostName(int id, char* out, size_t n) { snprintf(out, n, "dgsynth-%02d", clampId(id)); }                      // "dgsynth-07"
static inline void usbSerial(int id, uint64_t mac, char* out, size_t n) {                                                        // "DGS07-A1B2C3D4E5F6"
  snprintf(out, n, "DGS%02d-%012llX", clampId(id), (unsigned long long)(mac & 0xFFFFFFFFFFFFull));
}

}  // namespace pvdev

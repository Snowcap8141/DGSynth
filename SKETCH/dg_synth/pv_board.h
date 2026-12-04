// pv_board.h - Pin per scheda. Selezione: definire PV_BOARD_... prima di includere, oppure cambiare il default.
// Default: Guition JC4880P443. Alternativa: Waveshare ESP32-P4-WIFI6-Touch-LCD-4.3.
#pragma once
#include <Arduino.h>

#if !defined(PV_BOARD_GUITION_JC4880P443) && !defined(PV_BOARD_WAVESHARE_P4_43)
#define PV_BOARD_GUITION_JC4880P443 1
#endif

// Comuni a entrambe le schede: bus SD a 4 bit su pin IO-MUX fissi
static const int PV_SD_CLK = 43, PV_SD_CMD = 44, PV_SD_D0 = 39, PV_SD_D1 = 40, PV_SD_D2 = 41, PV_SD_D3 = 42;

#if defined(PV_BOARD_GUITION_JC4880P443)
// Guition JC4880P443C_I_W: ESP32-P4, ST7701 480x800 MIPI-DSI, GT911, ES8311 + NS4150.
// Solo uscita audio: nessun microfono. Pin audio/SD/I2C confermati dal progetto Galagone (config.h),
// gia' funzionante su questa scheda.
static const int PV_PIN_I2C_SDA  = 7,  PV_PIN_I2C_SCL = 8;      // codec e touch sullo stesso bus
static const int PV_PIN_I2S_MCLK = 13, PV_PIN_I2S_BCLK = 12, PV_PIN_I2S_WS = 10;
static const int PV_PIN_I2S_DOUT = 9;                           // dati verso il codec
static const int PV_PIN_I2S_DIN  = 48;                          // cablato ma inutile (nessun mic)
static const int PV_PIN_PA_EN    = 11;                          // enable NS4150
static const int PV_PA_ON_LEVEL  = HIGH;                        // confermato: HIGH = amplificatore acceso
static const int PV_ES8311_ADDR  = 0x18;                        // indirizzo I2C del codec (confermato)
static const int PV_SD_LDO_CHANNEL = -1;                        // -1 = non toccare. Se la SD non si monta provare 4 (TF_VCC)
static const int PV_PIN_MIDI_RX  = 52;                          // header esterno, accanto a GND; libero nei profili PAOLO e MARCO di Galagone
// Encoder rotativo con pulsante: stessi pin del profilo PAOLO di Galagone (contatti verso GND, pull-up interni)
static const int PV_PIN_ENC_A = 33, PV_PIN_ENC_B = 31, PV_PIN_ENC_SW = 28;
// DAC I2S esterno (es. PCM5102A) su un secondo controller I2S, in parallelo al codec della scheda.
// Sono i tre pin contigui 51-50-49 dell'header, subito sotto GPIO52 (MIDI).
static const int PV_EXT_I2S_BCK = 51, PV_EXT_I2S_WS = 50, PV_EXT_I2S_DOUT = 49;
// GPIO liberi sull'header esterno (dalla foto del connettore): 28-35, 49-52. Evitare 34/35 (strapping, da verificare).
// Usati da Galagone (profilo PAOLO): 28-35, 49-51. Libero in entrambi i profili: 52.
// Pin gia' occupati sulla scheda: 5 (LCD RST), 23 (backlight), 14-19 e 54 (ESP32-C6), 39-44 (SD)

#elif defined(PV_BOARD_WAVESHARE_P4_43)
// Waveshare ESP32-P4-WIFI6-Touch-LCD-4.3 (pin dalla wiki Waveshare)
static const int PV_PIN_I2C_SDA  = 7,  PV_PIN_I2C_SCL = 8;
static const int PV_PIN_I2S_MCLK = 13, PV_PIN_I2S_BCLK = 12, PV_PIN_I2S_WS = 10;
static const int PV_PIN_I2S_DOUT = 9;
static const int PV_PIN_I2S_DIN  = 11;                          // microfono (non usato)
static const int PV_PIN_PA_EN    = 53;
static const int PV_PA_ON_LEVEL  = HIGH;
static const int PV_ES8311_ADDR  = 0x18;
static const int PV_SD_LDO_CHANNEL = -1;
static const int PV_PIN_MIDI_RX  = 4;                           // CANDIDATO sull'header: da verificare sullo schema
// (Waveshare: pin dell'header NON verificati, solo proposti)
static const int PV_PIN_ENC_A = 30, PV_PIN_ENC_B = 31, PV_PIN_ENC_SW = 32;
static const int PV_EXT_I2S_BCK = 51, PV_EXT_I2S_WS = 50, PV_EXT_I2S_DOUT = 49;
#endif

// pv_display_esp.h - Pannello ST7701 (MIPI-DSI) e touch GT911 su Guition JC4880P443, solo ESP32-P4.
//
// Riusa i driver gia' collaudati in Galagone (cartella src/lcd): stessa sequenza, stessi tempi.
// Il disegno avviene in un framebuffer in PSRAM (pv_gfx.h); flushRows() lo copia sul pannello
// a fasce di 16 righe tramite un buffer in RAM interna, con la stessa sincronizzazione a semaforo
// (callback "color transfer done") usata da Galagone.
// Il touch NON usa la classe gt911_touch di Galagone (che abortisce in caso di errore): qui un
// errore di init significa solo "niente touch".
#pragma once
#include <Arduino.h>
#include "esp_heap_caps.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_mipi_dsi.h"
#include "driver/i2c_master.h"
#include "src/lcd/st7701_lcd.h"
#include "src/lcd/esp_lcd_touch.h"
#include "src/lcd/esp_lcd_touch_gt911.h"
extern "C" volatile uint32_t pv_gt911_reports;   // rapporti nuovi del GT911, anche quelli a zero dita (src/lcd/esp_lcd_touch_gt911.c)
#include "pv_gfx.h"

// Luminosita' del backlight 0..255 (255 = sempre acceso). Meno luce = meno corrente: aiuta contro il brownout.
#ifndef PV_BACKLIGHT
#define PV_BACKLIGHT 140
#endif
#define PV_BACKLIGHT_PIN 23

// Correzioni del tocco se gli assi risultassero invertiti (provare con la schermata di test)
#ifndef PV_TOUCH_SWAP_XY
#define PV_TOUCH_SWAP_XY 0
#endif
#ifndef PV_TOUCH_MIRROR_X
#define PV_TOUCH_MIRROR_X 0
#endif
#ifndef PV_TOUCH_MIRROR_Y
#define PV_TOUCH_MIRROR_Y 0
#endif

namespace pvd {

static st7701_lcd lcd(5);
static esp_lcd_panel_handle_t panel = NULL;
static SemaphoreHandle_t drawSem = NULL;
static uint16_t* bounce = NULL;
static const int BAND = 16;                    // dimensione del buffer di trasferimento, in righe da 480 pixel

static bool IRAM_ATTR onTransferDone(esp_lcd_panel_handle_t, esp_lcd_dpi_panel_event_data_t*, void*) {
  BaseType_t wake = pdFALSE;
  xSemaphoreGiveFromISR(drawSem, &wake);
  return wake == pdTRUE;
}

// Copia sul pannello il rettangolo fisico [x0,x1) x [y0,y1) del framebuffer. Le colonne sono multipli di 32 pixel (64 byte):
// indirizzi e larghezze allineati alla linea di cache, come richiede il DMA2D. Si invia solo quello che e' cambiato:
// cosi' il traffico verso PSRAM e pannello e' una frazione di prima e l'audio non ne risente.
static void flushRect(int x0, int y0, int x1, int y1) {
  if (!panel || !bounce) return;
  const int w = x1 - x0;
  int rowsPerChunk = (pvg::PW * BAND) / w;
  if (rowsPerChunk < 1) rowsPerChunk = 1;
  for (int y = y0; y < y1; y += rowsPerChunk) {
    const int n = (y1 - y < rowsPerChunk) ? (y1 - y) : rowsPerChunk;
    pvg::idle();                                                  // tra una fascia e l'altra sequencer e MIDI vanno avanti
    xSemaphoreTake(drawSem, portMAX_DELAY);                       // trasferimento precedente concluso
    const uint16_t* src = pvg::fb + (size_t)y * pvg::PW + x0;
    for (int r = 0; r < n; ++r) memcpy(bounce + (size_t)r * w, src + (size_t)r * pvg::PW, (size_t)w * sizeof(uint16_t));
    esp_lcd_panel_draw_bitmap(panel, x0, y, x1, y + n, bounce);
  }
}

// Accende il pannello (backlight spento), crea il framebuffer e collega pv_gfx. Il backlight
// va acceso con backlightOn() dopo il primo disegno completo.
static bool begin() {
  size_t fbBytes = (size_t)pvg::PW * pvg::PH * sizeof(uint16_t);
  uint16_t* fb = (uint16_t*)heap_caps_malloc(fbBytes, MALLOC_CAP_SPIRAM);
  bounce = (uint16_t*)heap_caps_aligned_alloc(64, (size_t)pvg::PW * BAND * sizeof(uint16_t), MALLOC_CAP_INTERNAL);   // allineato alla linea di cache
  if (!fb || !bounce) { Serial.println("Display: memoria insufficiente per il framebuffer"); return false; }
  memset(fb, 0, fbBytes);

  lcd.begin();                                                    // LDO PHY, bus DSI, ST7701, init (backlight resta spento)
  bsp_lcd_handles_t h;
  lcd.get_handle(&h);
  panel = h.panel;

  drawSem = xSemaphoreCreateBinary();
  xSemaphoreGive(drawSem);
  esp_lcd_dpi_panel_event_callbacks_t cbs = {};
  cbs.on_color_trans_done = onTransferDone;
  esp_lcd_dpi_panel_register_event_callbacks(panel, &cbs, NULL);

  pvg::init(fb, flushRect);
  pvg::flushAll();                                                // schermo nero
  vTaskDelay(pdMS_TO_TICKS(20));
  Serial.println("Display: ST7701 480x800 pronto");
  return true;
}

// Luminosita' attuale del backlight (0..255). Parte da PV_BACKLIGHT; negli avvii ridotti dopo un crash lo sketch la abbassa (meno corrente).
static int gBacklight = PV_BACKLIGHT;
static void setBacklightLevel(int v) { gBacklight = v < 0 ? 0 : (v > 255 ? 255 : v); }
static bool gBacklightPwm = false;                    // il PWM del backlight e' stato avviato

// retroilluminazione acceso/spento (usato per nascondere il lampo che una scrittura in flash puo' causare sul pannello)
static void backlightSet(bool on) {
  if (gBacklightPwm) ledcWrite(PV_BACKLIGHT_PIN, on ? gBacklight : 0);
  else if (gBacklight >= 255) lcd.example_bsp_set_lcd_backlight(on ? 1 : 0);        // (con il PWM non ancora avviato non si fa niente, come prima)
}

static void backlightOn() {
  if (gBacklight >= 255) { lcd.example_bsp_set_lcd_backlight(1); return; }
  if (!gBacklightPwm) { ledcAttach(PV_BACKLIGHT_PIN, 20000, 8); gBacklightPwm = true; }      // PWM a 20 kHz (fuori dalla banda audio)
  ledcWrite(PV_BACKLIGHT_PIN, gBacklight);
}

// ---- touch GT911 (stesso bus I2C del codec, creato in initAudioHw) ----
static esp_lcd_touch_handle_t tp = NULL;
static bool touchOk = false;

// true se qualcosa risponde a uno dei due indirizzi del GT911 (0x5D, 0x14) sul bus I2C: serve a sapere se il controller del touch c'e' (cavi, reset, alimentazione)
static bool touchProbe() {
  i2c_master_bus_handle_t bus = NULL;
  if (i2c_master_get_bus_handle(0, &bus) != ESP_OK || !bus) return false;
  return i2c_master_probe(bus, 0x5D, 50) == ESP_OK || i2c_master_probe(bus, 0x14, 50) == ESP_OK;
}

static bool touchBegin() {
  i2c_master_bus_handle_t bus = NULL;
  if (i2c_master_get_bus_handle(0, &bus) != ESP_OK || !bus) { Serial.println("Touch: bus I2C non disponibile"); return false; }
  static const uint8_t addrs[2] = {0x5D, 0x14};
  for (int k = 0; k < 2; ++k) {
    if (i2c_master_probe(bus, addrs[k], 50) != ESP_OK) continue;
    esp_lcd_panel_io_i2c_config_t ioCfg = ESP_LCD_TOUCH_IO_I2C_GT911_CONFIG();
    ioCfg.dev_addr = addrs[k];
    ioCfg.scl_speed_hz = 100000;
    esp_lcd_panel_io_handle_t io = NULL;
    if (esp_lcd_new_panel_io_i2c(bus, &ioCfg, &io) != ESP_OK) continue;
    esp_lcd_touch_config_t cfg = {};
    cfg.x_max = pvg::PW;
    cfg.y_max = pvg::PH;
    cfg.rst_gpio_num = GPIO_NUM_NC;
    cfg.int_gpio_num = GPIO_NUM_NC;
    if (esp_lcd_touch_new_i2c_gt911(io, &cfg, &tp) == ESP_OK) {
      touchOk = true;
      Serial.printf("Touch: GT911 trovato a 0x%02X\n", addrs[k]);
      return true;
    }
  }
  Serial.println("Touch: GT911 non trovato (l'interfaccia si vede ma non risponde al tocco)");
  return false;
}

// Tutte le dita dell'ultima lettura riuscita, in coordinate logiche (il GT911 ne legge fino a 5): servono alla pagina KEYS per gli accordi
static const int MAX_FINGERS = 5;
static int fingerN = 0, fingerX[MAX_FINGERS], fingerY[MAX_FINGERS];
// Ultima lettura: touchFresh = il GT911 ha mandato un rapporto nuovo (allora freshN e' il numero vero di dita, anche 0 = tutte alzate);
// false = nessun dato nuovo in questa lettura (succede spesso: il GT911 aggiorna ogni 10 ms circa), e non vuol dire che il dito si sia alzato
static bool touchFresh = false;
static int freshN = 0;
static uint32_t seenReports = 0;

// Legge il tocco e lo converte in coordinate LOGICHE dell'interfaccia (800x480). true = dito appoggiato. lx, ly = il primo dito.
static bool readTouch(int& lx, int& ly, int* rawX = nullptr, int* rawY = nullptr) {
  if (!touchOk) return false;
  esp_lcd_touch_read_data(tp);
  uint16_t x[MAX_FINGERS], y[MAX_FINGERS], s[MAX_FINGERS];
  uint8_t cnt = 0;
  bool pressed = esp_lcd_touch_get_coordinates(tp, x, y, s, &cnt, MAX_FINGERS);
  { const uint32_t r = pv_gt911_reports; touchFresh = r != seenReports; seenReports = r; }
  if (!pressed || cnt == 0) { if (touchFresh) freshN = 0; return false; }
  if (touchFresh) freshN = cnt;
  if (rawX) *rawX = x[0];
  if (rawY) *rawY = y[0];
  for (int i = 0; i < cnt; ++i) {
    int px = x[i], py = y[i];
#if PV_TOUCH_SWAP_XY
    { int t = px; px = py; py = t; }
#endif
#if PV_TOUCH_MIRROR_X
    px = pvg::PW - 1 - px;
#endif
#if PV_TOUCH_MIRROR_Y
    py = pvg::PH - 1 - py;
#endif
    if (px < 0) px = 0;
    if (px >= pvg::PW) px = pvg::PW - 1;
    if (py < 0) py = 0;
    if (py >= pvg::PH) py = pvg::PH - 1;
    pvg::toLogical(px, py, fingerX[i], fingerY[i]);
  }
  fingerN = cnt;
  lx = fingerX[0]; ly = fingerY[0];
  return true;
}

}  // namespace pvd

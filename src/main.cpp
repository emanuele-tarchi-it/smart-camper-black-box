#include <M5Unified.h>

#include "BmsBleClient.h"
#include "Config.h"
#include "Display.h"
#include "Log.h"

static BmsBleClient bms;
static Display display(M5.Display);
static Page page = Page::Battery;
static bool ready = false;
static uint32_t lastDrawMs = 0;

void setup() {
  auto cfg = M5.config();
  cfg.serial_baudrate = 115200;
  cfg.internal_imu = false;  // non usati in M1
  cfg.internal_rtc = false;
  cfg.internal_mic = false;
  cfg.internal_spk = false;
  cfg.external_display_value = 0;
  M5.begin(cfg);
  M5.Display.setRotation(1);

  LOG("AVVIO", "Computer di bordo camper, M1. BMS cercato: %s", BMS_NAME);
  LOG("AVVIO", "scheda M5 n. %d, display %dx%d, heap libero %u", static_cast<int>(M5.getBoard()),
      static_cast<int>(M5.Display.width()), static_cast<int>(M5.Display.height()),
      static_cast<unsigned>(ESP.getFreeHeap()));
  ready = bms.begin();
  if (!ready) {
    LOG("ERR", "avvio Bluetooth fallito");
    display.fatal("Bluetooth non avviato: riaccendi");
  }
}

void loop() {
  M5.update();
  if (ready) {
    const Page before = page;
    if (M5.BtnA.wasPressed()) page = Page::Battery;
    if (M5.BtnC.wasPressed()) page = Page::Cells;
    if (page != before || millis() - lastDrawMs >= config::kUiPeriodMs) {
      const BmsSnapshot snapshot = bms.snapshot();
      lastDrawMs = millis();
      display.render(snapshot, page, lastDrawMs);
    }
  }
  delay(10);
}

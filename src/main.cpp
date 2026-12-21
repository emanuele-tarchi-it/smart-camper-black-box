#include <M5Unified.h>
#include <esp_system.h>

#include "BmsBleClient.h"
#include "Config.h"
#include "Display.h"
#include "GpsReceiver.h"
#include "Log.h"
#include "NumberEditor.h"
#include "Odometer.h"
#include "OdometerStore.h"
#include "SdDiary.h"
#include "TripRecorder.h"

static BmsBleClient bms;
static Display display(M5.Display);
static GpsReceiver gps;
static Odometer odometer;
static OdometerStore odometerStore;
static NumberEditor editor;
static SdDiary card;
static Diary diary(card);
static TripRecorder recorder(diary);
static DiaryMenu menu(diary);

static Page page = Page::Battery;
static bool ready = false;
static bool editing = false;
static uint32_t lastPressMs = 0;
static uint8_t brightness = 0;
static double sessionMetres = 0;
static uint32_t lastDrawMs = 0;
static uint32_t lastBeatMs = 0;

static GpsView gpsView() {
  GpsView view = {};
  gps.fill(view);
  view.odometerSet = odometer.started();
  view.odometerMetres = odometer.metres();
  view.sessionMetres = sessionMetres;
  return view;
}

static Moment currentMoment(const GpsView& view) {
  Moment moment = {};
  if (view.receiving && view.timeValid) moment.utcSeconds = view.utcSeconds;
  moment.hasPosition = gpsFresh(view, millis());
  moment.position = view.position;
  if (view.odometerSet) moment.odometerMetres = static_cast<uint32_t>(view.odometerMetres);
  return moment;
}

static void openMenu() {
  // Unico momento in cui si ritenta la scheda: puo' richiedere qualche istante.
  if (!card.mounted() && card.begin(diary)) recorder.begin();
  menu.start();
}

static void nextBrightness() {
  brightness = (brightness + 1) % sizeof(config::kBrightness);
  M5.Display.setBrightness(config::kBrightness[brightness]);
}

static void confirmOdometer() {
  switch (odometer.correct(editor.value() * 1000.0)) {
    case Odometer::Correction::Started: LOG("ODO", "valore iniziale inserito"); break;
    case Odometer::Correction::Learned: LOG("ODO", "corretto, fattore %.4f", odometer.factor()); break;
    case Odometer::Correction::ValueOnly: LOG("ODO", "corretto, tratto troppo corto per il fattore"); break;
    case Odometer::Correction::Implausible: LOG("ODO", "corretto, scarto eccessivo: fattore invariato"); break;
  }
  odometerStore.save(odometer);
  editing = false;
}

// Restituisce true se lo schermo va ridisegnato subito.
static bool handleButtons(const GpsView& view) {
  const bool a = M5.BtnA.wasPressed();
  const bool b = M5.BtnB.wasPressed();
  const bool c = M5.BtnC.wasPressed();
  if ((editing || menu.open()) && (gpsMoving(view, millis()) || millis() - lastPressMs >= config::kEditTimeoutMs)) {
    editing = false;
    menu.close();
    return true;
  }
  if (!a && !b && !c) return false;
  lastPressMs = millis();
  if (editing) {
    if (a) editor.increment();
    if (c) editor.nextDigit();
    if (b) confirmOdometer();
    return true;
  }
  if (menu.open()) {
    if (a) menu.pressA();
    if (c) menu.pressC();
    if (b) menu.pressB(currentMoment(view));
    return true;
  }
  if (b && page == Page::Diary) {
    if (!gpsMoving(view, millis())) openMenu();
    lastPressMs = millis();
    return true;
  }
  if (a) page = previousPage(page);
  if (c) page = nextPage(page);
  if (b && page != Page::Gps) nextBrightness();
  if (b && page == Page::Gps && !gpsMoving(view, millis())) {
    editor.begin(static_cast<uint32_t>(odometer.metres() / 1000), 6, 0);
    editing = true;
  }
  return true;
}

void setup() {
  auto cfg = M5.config();
  cfg.serial_baudrate = 115200;
  cfg.internal_imu = false;  // non usati
  cfg.internal_rtc = false;
  cfg.internal_mic = false;
  cfg.internal_spk = false;
  cfg.external_display_value = 0;
  M5.begin(cfg);
  M5.Display.setRotation(1);
  M5.Display.setBrightness(config::kBrightness[brightness]);

  LOG("AVVIO", "Smart Camper Black Box %s, compilato %s. BMS cercato: %s", SCBB_VERSION, __DATE__, BMS_NAME);
  LOG("AVVIO", "scheda M5 n. %d, display %dx%d, heap libero %u", static_cast<int>(M5.getBoard()),
      static_cast<int>(M5.Display.width()), static_cast<int>(M5.Display.height()),
      static_cast<unsigned>(ESP.getFreeHeap()));
  // 1 = accensione, 4-7 = errore o watchdog, 9 = calo di tensione (esp_reset_reason_t).
  LOG("AVVIO", "motivo dell'ultimo riavvio: %d", static_cast<int>(esp_reset_reason()));
  odometerStore.begin(odometer);
  if (card.begin(diary)) recorder.begin();
  gps.begin();
  ready = bms.begin();
  if (!ready) {
    LOG("ERR", "avvio Bluetooth fallito");
    display.fatal("Bluetooth non avviato: riaccendi");
  }
}

void loop() {
  M5.update();
  if (ready) {
    const double metres = gps.poll();
    odometer.addGpsMetres(metres);
    sessionMetres += metres;
    if (odometer.started()) odometerStore.poll(odometer, gps.moving());

    const GpsView view = gpsView();
    if (card.mounted()) recorder.update(millis(), gpsFresh(view, millis()), view.speedMmS, currentMoment(view));
    if (handleButtons(view) || millis() - lastDrawMs >= config::kUiPeriodMs) {
      const BmsSnapshot snapshot = bms.snapshot();
      lastDrawMs = millis();
      if (editing) {
        display.renderEditor("Contachilometri del cruscotto", "km", "Solo da fermo. Solo chilometri interi.", editor);
      } else if (menu.open()) {
        MenuView menuView;
        menu.view(menuView);
        display.renderMenu(menuView, menu.editor());
      } else {
        display.render(snapshot, view, diary, card.mounted(), page, lastDrawMs);
      }
    }
  }
  if (millis() - lastBeatMs >= 60000) {
    lastBeatMs = millis();
    LOG("VITA", "acceso da %lu min, heap libero %u, minimo %u, eventi non salvati %lu", millis() / 60000UL,
        static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMinFreeHeap()),
        static_cast<unsigned long>(recorder.lostEvents()));
  }
  delay(10);
}

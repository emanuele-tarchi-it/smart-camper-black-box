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
#include "NvsKeyStore.h"
#include "SdCard.h"
#include "TripRecorder.h"
#include "Vault.h"
#include "VaultMenu.h"

// Le funzioni crittografiche usano piu' stack degli 8 KB predefiniti.
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

static BmsBleClient bms;
static Display display(M5.Display);
static GpsReceiver gps;
static Odometer odometer;
static OdometerStore odometerStore;
static NumberEditor editor;
static SdCard card;
static NvsKeyStore keyStore;
static Vault vault(card, keyStore);
static Diary diary(vault);
static TripRecorder recorder(diary);
static DiaryMenu menu(diary);
static VaultMenu vaultMenu(vault, diary);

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
  if (vault.state() == VaultState::Unlocked) {
    menu.start();
  } else if (vault.state() != VaultState::Reading) {
    vaultMenu.start(millis());
  }
}

static const char* vaultText(VaultState state) {
  switch (state) {
    case VaultState::NotConfigured: return "non attivo: non registra nulla";
    case VaultState::KeyError: return "sospeso: chiave illeggibile";
    case VaultState::NoCard: return "sospeso: microSD assente o illeggibile";
    case VaultState::FileMissing: return "sospeso: file non trovato";
    case VaultState::FileShortened: return "sospeso: mancano righe";
    case VaultState::Locked: return "bloccato: registra cifrato";
    case VaultState::Reading: return "rilettura";
    case VaultState::Unlocked: return "sbloccato";
  }
  return "?";
}

// Rilettura, blocco automatico e log dello stato. Nel log mai chiavi, PIN,
// posizioni o contenuto del diario.
static void updateVault(bool moving) {
  static VaultState last = VaultState::NotConfigured;
  static bool first = true;
  static uint32_t readingMs = 0;
  if (vault.state() == VaultState::Reading && !vault.readStep(diary, 2)) {
    LOG("SD", "diario riletto in %lu ms: %lu righe, %lu rovinate, %lu mancanti", millis() - readingMs,
        static_cast<unsigned long>(vault.goodLines()), static_cast<unsigned long>(vault.badLines()),
        static_cast<unsigned long>(vault.missingLines()));
  }
  const bool readable = vault.state() == VaultState::Unlocked || vault.state() == VaultState::Reading;
  const bool expired = moving || millis() - lastPressMs >= config::kDiaryLockMs;
  if ((readable && expired) || (!readable && !diary.blind()) || menu.takeLockRequest()) {
    menu.close();
    vault.lock(diary);
  }
  if (first || vault.state() != last) {
    first = false;
    last = vault.state();
    if (last == VaultState::Reading) readingMs = millis();
    LOG("DIARI", "%s", vaultText(last));
  }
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
  if (vaultMenu.open() && (gpsMoving(view, millis()) || millis() - lastPressMs >= vaultMenu.timeoutMs())) {
    vaultMenu.close();
    return true;
  }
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
  if (vaultMenu.open()) {
    if (a) vaultMenu.pressA();
    if (c) vaultMenu.pressC();
    if (b) {
      const uint32_t start = millis();
      vaultMenu.pressB(currentMoment(view), start);
      // Attivazione, PIN e righe cifrate: tempi da misurare sull'hardware.
      if (millis() - start >= 20) LOG("DIARI", "operazione in %lu ms", millis() - start);
    }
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
  vault.begin(diary);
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
    updateVault(gpsMoving(view, millis()));
    // Prima dell'attivazione le partenze e le soste non vengono nemmeno cercate.
    if (vault.configured() && vault.state() != VaultState::Reading) {
      recorder.update(millis(), gpsFresh(view, millis()), view.speedMmS, currentMoment(view));
    }
    if (handleButtons(view) || millis() - lastDrawMs >= config::kUiPeriodMs) {
      const BmsSnapshot snapshot = bms.snapshot();
      lastDrawMs = millis();
      if (editing) {
        display.renderEditor("Contachilometri del cruscotto", "km", "Solo da fermo. Solo chilometri interi.", editor);
      } else if (vaultMenu.open()) {
        display.renderVaultMenu(vaultMenu, lastDrawMs);
      } else if (menu.open()) {
        MenuView menuView;
        menu.view(menuView);
        display.renderMenu(menuView, menu.editor());
      } else {
        display.render(snapshot, view, diary, vault, page, lastDrawMs);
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

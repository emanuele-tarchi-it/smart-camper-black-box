#include <M5Unified.h>
#include <esp_system.h>

#include "BmsBleClient.h"
#include "ClockSetting.h"
#include "Config.h"
#include "DiaryMenu.h"
#include "Display.h"
#include "EnergyCard.h"
#include "GpsReceiver.h"
#include "Log.h"
#include "NumberEditor.h"
#include "Odometer.h"
#include "OdometerStore.h"
#include "NvsKeyStore.h"
#include "RefuelWatch.h"
#include "SdCard.h"
#include "SetupMenu.h"
#include "StationCard.h"
#include "TripRecorder.h"
#include "Vault.h"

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
static DiaryWriter diary(vault);
static TripRecorder recorder(diary);
static DiaryMenu menu(vault, diary);
static SetupMenu setupMenu(vault);
static StationCard stationCard(card);
static StationFinder stations(stationCard);
static RefuelWatch refuelWatch(stations);
static EnergyMeter energyMeter;
static EnergyCard energyCard(card);
static EnergyLog energyLog(energyCard);

static Page page = Page::Battery;
static bool ready = false;
static bool editing = false;
static bool settingClock = false;
static bool showingStations = false;
static bool questionShown = false;
static uint32_t questionMs = 0;  // da quando e' sullo schermo
static bool holdingB = false;  // B premuto sulla pagina GPS, non ancora rilasciato
static bool automaticSummerTime = true;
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
  view.automaticSummerTime = automaticSummerTime;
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
  if (vault.recording()) {
    menu.start();
  } else {
    setupMenu.start();
  }
}

static const char* vaultText(VaultState state) {
  switch (state) {
    case VaultState::NotConfigured: return "non attivo: non registra nulla";
    case VaultState::KeyError: return "sospeso: chiave illeggibile";
    case VaultState::NoCard: return "sospeso: microSD assente o illeggibile";
    case VaultState::FileMissing: return "sospeso: file non trovato";
    case VaultState::FileShortened: return "sospeso: mancano righe";
    case VaultState::Recording: return "registra, cifrato";
  }
  return "?";
}

static const char* stepText(ActivationStep step) {
  switch (step) {
    case ActivationStep::None: break;
    case ActivationStep::Crypto: return "cifratura";
    case ActivationStep::Mount: return "microSD montata";
    case ActivationStep::Create: return "file creato";
    case ActivationStep::ReadBack: return "file riletto";
    case ActivationStep::LastNumber: return "memoria interna: numero di riga";
    case ActivationStep::PendingRefuel: return "memoria interna: rifornimento";
    case ActivationStep::Keys: return "memoria interna: chiavi";
    case ActivationStep::Cleanup: return "file incompleto tolto dalla microSD";
  }
  return "?";
}

static void logActivationStep(ActivationStep step, bool ok) {
  LOG(ok ? "DIARI" : "ERR", "attivazione E%u, %s: %s", static_cast<unsigned>(step), stepText(step), ok ? "ok" : "FALLITO");
}

// Nel log mai chiavi, codice, posizioni o contenuto del diario.
static void logVault() {
  static VaultState last = VaultState::NotConfigured;
  static bool first = true;
  if (!first && vault.state() == last) return;
  first = false;
  last = vault.state();
  LOG("DIARI", "%s; righe %lu, rovinate %lu, mancanti %lu", vaultText(last), static_cast<unsigned long>(vault.goodLines()),
      static_cast<unsigned long>(vault.badLines()), static_cast<unsigned long>(vault.missingLines()));
}

static const char* stationsText(StationFile state) {
  switch (state) {
    case StationFile::NotChecked: break;
    case StationFile::Missing: return "assente: nessuna domanda alle soste";
    case StationFile::Damaged: return "rovinato: nessuna domanda alle soste";
    case StationFile::Ready: return "pronto";
  }
  return "non controllato";
}

// Mai dove si e' cercato, ne' che cosa si e' trovato.
static void logStations() {
  static StationFile last = StationFile::NotChecked;
  if (stations.state() == last) return;
  last = stations.state();
  LOG("DISTR", "file %s; distributori %lu", stationsText(last),
      static_cast<unsigned long>(last == StationFile::Ready ? stations.stationCount() : 0));
}

// La domanda aspetta che si chiudano menu e inserimenti, e un diario che registra.
static bool questionVisible() {
  return refuelWatch.prompt().asking() && vault.recording() && !editing && !settingClock && !showingStations &&
         !setupMenu.open() && !menu.open();
}

static void answerQuestion(bool a, bool b, bool c) {
  RefuelPrompt& prompt = refuelWatch.prompt();
  if (b) {
    const Moment moment = prompt.questionMoment();
    // Non salvato: non va perso, si richiede alla prossima sosta.
    prompt.answer(menu.saveRefuel(moment) ? RefuelPrompt::Answer::Yes : RefuelPrompt::Answer::Later);
  } else if (a) {
    prompt.answer(RefuelPrompt::Answer::No);
  } else if (c) {
    prompt.answer(RefuelPrompt::Answer::Later);
  }
}

static const char* energyText(EnergyLogState state) {
  switch (state) {
    case EnergyLogState::Off: return "non salvo: il diario non registra";
    case EnergyLogState::Ready: return "pronto, cifrato";
    case EnergyLogState::Damaged: return "non salvo: file rovinato";
    case EnergyLogState::Failed: return "scrittura non riuscita";
  }
  return "?";
}

static void useEnergyLog() {
  static bool first = true;
  static EnergyLogState last = EnergyLogState::Off;
  const uint32_t start = millis();
  energyLog.use(vault.writeKeys());
  if (!first && energyLog.state() == last) return;
  first = false;
  last = energyLog.state();
  LOG("ENERG", "%s; controllo in %lu ms", energyText(last), millis() - start);
}

// Le letture sono quelle gia' fatte per il display: al BMS non si chiede altro.
static void pollEnergy(uint32_t utcSeconds) {
  useEnergyLog();
  energyMeter.update(millis(), bms.snapshot());
  EnergySample sample;
  if (!energyMeter.take(sample) || energyLog.state() == EnergyLogState::Off) return;
  const uint32_t start = millis();
  bool saved = energyLog.write(sample, energyMeter.uptimeMs(), utcSeconds);
  if (!saved && energyLog.state() == EnergyLogState::Failed) {
    vault.refresh();  // scheda tolta e rimessa: si rimonta e si riprova una volta
    useEnergyLog();
    saved = energyLog.write(sample, energyMeter.uptimeMs(), utcSeconds);
  }
  LOG(saved ? "ENERG" : "ERR", "tratto di %lu s %s in %lu ms; righe %lu, perse %lu", static_cast<unsigned long>(sample.span.seconds()),
      saved ? "salvato" : "NON salvato", millis() - start, static_cast<unsigned long>(energyLog.saved()),
      static_cast<unsigned long>(energyLog.lost()));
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

// Sulla pagina GPS il pulsante B vale al rilascio: breve ODO, lungo ora legale.
static bool handleGpsButton() {
  if (!holdingB) return false;
  if (M5.BtnB.pressedFor(config::kHoldMs)) {
    settingClock = true;
  } else if (M5.BtnB.wasReleased()) {
    editor.begin(static_cast<uint32_t>(odometer.metres() / 1000), 6, 0);
    editing = true;
  } else {
    return false;
  }
  holdingB = false;
  lastPressMs = millis();
  return true;
}

// Restituisce true se lo schermo va ridisegnato subito.
static bool handleButtons(const GpsView& view) {
  const bool a = M5.BtnA.wasPressed();
  const bool b = M5.BtnB.wasPressed();
  const bool c = M5.BtnC.wasPressed();
  if (setupMenu.open() && (gpsMoving(view, millis()) || millis() - lastPressMs >= setupMenu.timeoutMs())) {
    setupMenu.close();
    return true;
  }
  if ((editing || settingClock || showingStations || menu.open()) &&
      (gpsMoving(view, millis()) || millis() - lastPressMs >= config::kEditTimeoutMs)) {
    editing = settingClock = showingStations = false;
    menu.close();
    return true;
  }
  if (questionVisible()) {
    holdingB = false;
    if (!questionShown) {
      questionShown = true;
      questionMs = millis();
      return true;
    }
    if ((!a && !b && !c) || millis() - questionMs < config::kQuestionGuardMs) return false;
    lastPressMs = millis();
    answerQuestion(a, b, c);
    return true;
  }
  questionShown = false;
  if (a || c || gpsMoving(view, millis())) holdingB = false;
  if (handleGpsButton()) return true;
  if (!a && !b && !c) return false;
  lastPressMs = millis();
  if (editing) {
    if (a) editor.increment();
    if (c) editor.nextDigit();
    if (b) confirmOdometer();
    return true;
  }
  if (settingClock) {
    if (a) {
      automaticSummerTime = !automaticSummerTime;
      saveAutomaticSummerTime(automaticSummerTime);
    }
    if (b) settingClock = false;
    return true;
  }
  if (showingStations) {
    if (b) showingStations = false;
    return true;
  }
  if (setupMenu.open()) {
    if (a) setupMenu.pressA();
    if (c) setupMenu.pressC();
    if (b) {
      const uint32_t start = millis();
      setupMenu.pressB();
      if (millis() - start >= 20) LOG("DIARI", "operazione in %lu ms", millis() - start);
    }
    return true;
  }
  if (menu.open()) {
    if (a) menu.pressA();
    if (c) menu.pressC();
    if (b) {
      const uint32_t start = millis();
      menu.pressB(currentMoment(view));
      if (millis() - start >= 20) LOG("DIARI", "operazione in %lu ms", millis() - start);
    }
    if (menu.takeManualRefuel()) refuelWatch.prompt().refuelSavedManually();
    if (menu.takeNewDiaryRequest()) setupMenu.startNewDiary();
    if (menu.takeStationsRequest()) {
      stations.check();
      showingStations = true;
      lastPressMs = millis();
    }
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
  if (b && page == Page::Gps && !gpsMoving(view, millis())) holdingB = true;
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
  automaticSummerTime = loadAutomaticSummerTime();
  const uint32_t start = millis();
  vault.onActivationStep(logActivationStep);
  vault.begin();
  LOG("DIARI", "controllo del file in %lu ms", millis() - start);
  // Senza diario non si chiede nulla: il file non serve e la scheda non si tocca.
  if (vault.configured()) {
    const uint32_t stationsStart = millis();
    stations.check();
    logStations();
    LOG("DISTR", "controllo del file in %lu ms", millis() - stationsStart);
  }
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
    if (odometer.started()) odometerStore.poll(odometer, gps.motion().state() == Motion::Driving);

    const GpsView view = gpsView();
    logVault();
    // Prima dell'attivazione partenze e soste non vengono annotate, nemmeno dopo.
    recorder.update(millis(), gps.motion(), currentMoment(view), vault.configured());
    refuelWatch.update(millis(), gps.motion(), currentMoment(view), sessionMetres,
                       vault.configured() ? vault.activations() + 1 : 0);
    logStations();
    pollEnergy(currentMoment(view).utcSeconds);
    if (handleButtons(view) || millis() - lastDrawMs >= config::kUiPeriodMs) {
      const BmsSnapshot snapshot = bms.snapshot();
      lastDrawMs = millis();
      if (editing) {
        display.renderEditor("Contachilometri del cruscotto", "km", "Solo da fermo. Solo chilometri interi.", editor);
      } else if (settingClock) {
        display.renderClock(view);
      } else if (showingStations) {
        display.renderStations(stations, automaticSummerTime);
      } else if (questionVisible()) {
        display.renderQuestion(refuelWatch.prompt(), stations.attribution(), snapshot, automaticSummerTime, lastDrawMs);
      } else if (setupMenu.open()) {
        display.renderSetup(setupMenu);
      } else if (menu.open()) {
        MenuView menuView;
        menu.view(menuView);
        display.renderMenu(menuView, menu.editor());
      } else if (page == Page::Energy) {
        display.renderEnergy(snapshot, energyMeter, energyLog, vault, lastDrawMs);
      } else {
        display.render(snapshot, view, vault, page, lastDrawMs);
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

#include <M5Unified.h>
#include <esp_system.h>

#include "Bench.h"
#include "BmsBleClient.h"
#include "ClockSetting.h"
#include "Config.h"
#include "DiaryMenu.h"
#include "Display.h"
#include "GpsReceiver.h"
#include "Log.h"
#include "NumberEditor.h"
#include "Odometer.h"
#include "OdometerStore.h"
#include "NvsKeyStore.h"
#include "NvsVictronKeys.h"
#include "RefuelWatch.h"
#include "SdCard.h"
#include "SerialLine.h"
#include "SetupMenu.h"
#include "StationCard.h"
#include "TripRecorder.h"
#include "Vault.h"
#include "VictronMenu.h"

// Le funzioni crittografiche usano piu' stack degli 8 KB predefiniti.
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

static VictronListener victronListener;
static BmsBleClient bms(victronListener);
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
static NvsVictronKeys victronKeys(SCBB_VICTRON_BANCO ? "scbbvicb" : "scbbvic");
static victron::VictronWatch victronWatch(victronKeys);
static VictronMenu victronMenu(victronWatch);
static SerialLine serialLine;
#if SCBB_VICTRON_BANCO
static Bench bench;
#endif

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
         !setupMenu.open() && !menu.open() && !victronMenu.open();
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

// Mai chiavi, indirizzi o annunci grezzi: solo stati e valori.
static void logVictron() {
  static victron::VictronWatch::Status last[victron::kSlotCount] = {};
  static uint32_t lastMs = 0;
  static bool lastWanted = false;
  if (victronListener.wanted() != lastWanted) {
    lastWanted = !lastWanted;
    LOG("VICT", "%s", lastWanted ? "ascolto gli annunci" : "ascolto spento");
  }
  const bool due = victronListener.wanted() && millis() - lastMs >= config::kVictronLogMs;
  if (due) {
    lastMs = millis();
    LOG("VICT", "annunci Victron %lu dall'avvio; ultimi 30 s: %lu pacchetti radio, persi %lu, avvii falliti %lu",
        static_cast<unsigned long>(victronWatch.heard()), static_cast<unsigned long>(victronListener.takePackets()),
        static_cast<unsigned long>(victronListener.takeDropped()), static_cast<unsigned long>(victronListener.takeFailures()));
  }
  for (uint8_t i = 0; i < victron::kSlotCount; ++i) {
    const victron::Slot slot = static_cast<victron::Slot>(i);
    const victron::VictronWatch::Status status = victronWatch.status(slot, millis());
    const bool changed = status != last[i];
    last[i] = status;
    if (changed) LOG("VICT", "%s: %s", victron::slotName(slot), victron::toString(status));
    char text[128];
    if ((changed || due) && status == victron::VictronWatch::Status::Fresh &&
        victronLogLine(victronWatch, slot, text, sizeof(text))) {
      LOG("VICT", "%s", text);
    }
  }
}

// Le righe dal cavo contano solo mentre il menu aspetta una chiave.
static void readSerial() {
#if !SCBB_VICTRON_BANCO
  if (!victronMenu.receiving()) {
    serialLine.discard();
    return;
  }
#endif
  char* line = serialLine.poll();
  if (line == nullptr) return;
#if SCBB_VICTRON_BANCO
  if (bench.onLine(line)) return;
#endif
  switch (victronMenu.onLine(line)) {
    case VictronMenu::Line::Ignored: break;
    case VictronMenu::Line::Saved: LOG("VICT", "chiave salvata per %s", victron::slotName(victronMenu.slot())); break;
    case VictronMenu::Line::Invalid: LOG("VICT", "chiave non valida: servono 32 cifre esadecimali"); break;
    case VictronMenu::Line::NotSaved: LOG("ERR", "chiave Victron non salvata"); break;
  }
  lastPressMs = millis();
}

static void pollVictron() {
  static bool receiving = false;
  static uint32_t askedMs = 0;
  readSerial();
  victronListener.want(victronWatch.hasKeys() || page == Page::Victron);
  VictronPacket packet;
  while (victronListener.receive(packet)) {
#if SCBB_VICTRON_BANCO
    const uint64_t received = packet.transmitter;
    // Windows cambia indirizzo a ogni annuncio, un Victron no: sul banco il PC conta come uno per tipo.
    if (packet.length > 9 && packet.data[9] == 0) packet.transmitter = packet.data[6];
#endif
    victronWatch.onAdvertisement(packet.transmitter, packet.data, packet.length, millis());
#if SCBB_VICTRON_BANCO
    // Quale trasmettitore, senza indirizzo intero: come nelle righe SCAN del BMS.
    if (packet.length > 9) {
      LOG("BANCO", "..%02x modello 0x%04X tipo %u contatore %u %s", static_cast<unsigned>(received & 0xFF),
          packet.data[4] | packet.data[5] << 8, packet.data[6], packet.data[7] | packet.data[8] << 8, packet.data[9] == 0 ? "chiave finta" : "altra chiave");
    }
#endif
  }
  // Lo legge tools/victron_key.py. Si ripete: il programma puo' partire dopo.
  if (victronMenu.receiving() && (!receiving || millis() - askedMs >= 2000)) {
    askedMs = millis();
    LOG("VICT", "ATTENDO CHIAVE %s", victron::slotName(victronMenu.slot()));
  }
  receiving = victronMenu.receiving();
  logVictron();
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
#if SCBB_VICTRON_BANCO
  const bool a = M5.BtnA.wasPressed() || bench.a;
  const bool b = M5.BtnB.wasPressed() || bench.b;
  const bool c = M5.BtnC.wasPressed() || bench.c;
  bench.clear();
#else
  const bool a = M5.BtnA.wasPressed();
  const bool b = M5.BtnB.wasPressed();
  const bool c = M5.BtnC.wasPressed();
#endif
  if (setupMenu.open() && (gpsMoving(view, millis()) || millis() - lastPressMs >= setupMenu.timeoutMs())) {
    setupMenu.close();
    return true;
  }
  if (victronMenu.open() &&
      (gpsMoving(view, millis()) ||
       millis() - lastPressMs >= (victronMenu.receiving() ? VictronMenu::kReceiveTimeoutMs : config::kEditTimeoutMs))) {
    victronMenu.close();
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
  if (victronMenu.open()) {
    if (a) victronMenu.pressA();
    if (c) victronMenu.pressC();
    if (b) victronMenu.pressB();
    return true;
  }
  if (b && page == Page::Victron) {
    if (!gpsMoving(view, millis())) victronMenu.start();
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
  victronWatch.begin();
  LOG("VICT", "chiavi: SmartShunt %s, Orion-Tr %s%s", victronWatch.hasKey(victron::Slot::Shunt) ? "presente" : "assente",
      victronWatch.hasKey(victron::Slot::Orion) ? "presente" : "assente", SCBB_VICTRON_BANCO ? " (BANCO DI PROVA)" : "");
  if (!victronListener.begin()) LOG("ERR", "ascolto Victron non disponibile");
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
    pollVictron();
    // Prima dell'attivazione partenze e soste non vengono annotate, nemmeno dopo.
    recorder.update(millis(), gps.motion(), currentMoment(view), vault.configured());
    refuelWatch.update(millis(), gps.motion(), currentMoment(view), sessionMetres,
                       vault.configured() ? vault.activations() + 1 : 0);
    logStations();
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
      } else if (victronMenu.open()) {
        MenuView menuView;
        victronMenu.view(menuView);
        display.renderMenu(menuView, menu.editor());
      } else {
        display.render(snapshot, view, vault, victronWatch, page, lastDrawMs);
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

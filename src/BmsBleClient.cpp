#include "BmsBleClient.h"

#include "Config.h"
#include "Log.h"
#include "UiText.h"

namespace {

// Servizio e caratteristiche forniti nelle specifiche di M1 e confermati
// dalle fonti in docs/bms-jbd-protocol.md.
const NimBLEUUID kService(static_cast<uint16_t>(0xFF00));
const NimBLEUUID kNotify(static_cast<uint16_t>(0xFF01));
const NimBLEUUID kWrite(static_cast<uint16_t>(0xFF02));

const UBaseType_t kQueueLength = 8;
const uint32_t kTaskStack = 8192;
const uint32_t kFullListEvery = 10;  // elenco completo dei dispositivi 1 volta su 10

const PollScheduler::Timing kTiming = {config::kBasicPeriodMs, config::kCellsPeriodMs, config::kResponseTimeoutMs,
                                       config::kDataTimeoutMs};

}  // namespace

BmsBleClient::BmsBleClient(VictronListener& victron)
    : mutex_(nullptr),
      shared_(),
      notifications_(nullptr),
      droppedNotifications_(0),
      disconnected_(true),
      disconnectReason_(0),
      victron_(victron),
      client_(nullptr),
      tx_(nullptr),
      scheduler_(kTiming),
      dataLog_(3, 30000),
      cellsLog_(2, 60000),
      errorLog_(5, 5000),
      fragmentLog_(4, 60000),
      scans_(0) {}

bool BmsBleClient::begin() {
  mutex_ = xSemaphoreCreateMutex();
  notifications_ = xQueueCreate(kQueueLength, sizeof(Notification));
  if (mutex_ == nullptr || notifications_ == nullptr) return false;
  if (!NimBLEDevice::init("")) return false;
  client_ = NimBLEDevice::createClient();
  if (client_ == nullptr) return false;
  client_->setClientCallbacks(this, false);
  client_->setConnectTimeout(config::kConnectTimeoutMs);
  client_->setConnectRetries(1);
  return xTaskCreatePinnedToCore(taskEntry, "bms", kTaskStack, this, 1, nullptr, 0) == pdPASS;
}

BmsSnapshot BmsBleClient::snapshot() const {
  xSemaphoreTake(mutex_, portMAX_DELAY);
  const BmsSnapshot copy = shared_;
  xSemaphoreGive(mutex_);
  return copy;
}

void BmsBleClient::setState(LinkState state, const char* detail, uint32_t retryAtMs) {
  xSemaphoreTake(mutex_, portMAX_DELAY);
  shared_.state = state;
  strlcpy(shared_.detail, detail, sizeof(shared_.detail));
  shared_.retryAtMs = retryAtMs;
  shared_.failures = machine_.failures();
  xSemaphoreGive(mutex_);
  LOG("STATO", "%s%s%s", stateTitle(state), detail[0] ? ": " : "", detail);
}

void BmsBleClient::taskEntry(void* self) { static_cast<BmsBleClient*>(self)->run(); }

void BmsBleClient::run() {
  NimBLEAddress address;
  const char* problem = nullptr;
  for (;;) {
    switch (machine_.step()) {
      case LinkMachine::Step::Scan:
        problem = findBms(address);
        machine_.onScanned(problem == nullptr);
        break;
      case LinkMachine::Step::Connect:
        problem = connectAndSubscribe(address);
        if (problem != nullptr) closeLink();
        machine_.onConnected(problem == nullptr);
        break;
      case LinkMachine::Step::Read:
        problem = exchangeData();
        victron_.stop();
        closeLink();
        setState(LinkState::Disconnected, problem);
        vTaskDelay(pdMS_TO_TICKS(1500));  // il tempo di leggerlo sul display
        machine_.onLinkEnded();
        break;
      case LinkMachine::Step::Wait:
        LOG("RETE", "%u tentativi falliti, riprovo tra %lu s", machine_.failures(),
            static_cast<unsigned long>(machine_.waitMs() / 1000));
        setState(LinkState::Retrying, problem, millis() + machine_.waitMs());
        waitListening(machine_.waitMs());
        machine_.onWaited();
        break;
    }
  }
}

// L'attesa fra due tentativi e' tempo libero per la radio: si ascolta Victron.
void BmsBleClient::waitListening(uint32_t ms) {
  const uint32_t start = millis();
  while (millis() - start < ms) {
    victron_.service();
    vTaskDelay(pdMS_TO_TICKS(100));
  }
  victron_.stop();
}

const char* BmsBleClient::findBms(NimBLEAddress& address) {
  setState(LinkState::Scanning);
  const bool listAll = scans_++ % kFullListEvery == 0;

  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setActiveScan(true);  // il nome puo' stare nella risposta alla scansione
  // Si aspetta la fine della scansione, cosi' si notano eventuali omonimi.
  const NimBLEScanResults results = scan->getResults(config::kScanMs, false);

  const NimBLEAdvertisedDevice* best = nullptr;
  DeviceMatch bestMatch = DeviceMatch::None;
  uint8_t sameName = 0;
  uint8_t otherBms = 0;
  for (const NimBLEAdvertisedDevice* device : results) {
    const std::string name = device->getName();
    const DeviceMatch match = matchDevice(name.c_str(), device->isAdvertisingService(kService), BMS_NAME);
    if (listAll || match != DeviceMatch::None) {
      // Il nome degli estranei e' un dato personale ("iPhone di ..."): si mostra
      // solo per i possibili BMS, o per tutti con SCBB_LOG_ALL_NAMES=1.
      const bool showName = match != DeviceMatch::None || SCBB_LOG_ALL_NAMES;
      char shortAddress[12];
      maskAddress(shortAddress, sizeof(shortAddress), device->getAddress().toString().c_str());
      LOG("SCAN", "%s  %4d dBm  %s%s", shortAddress, device->getRSSI(),
          name.empty() ? "(senza nome)" : showName ? name.c_str() : "(altro dispositivo)",
          match == DeviceMatch::Name          ? "  <- nome cercato"
          : match == DeviceMatch::ServiceOnly ? "  <- annuncia FF00, altro nome"
                                              : "");
    }
    if (match == DeviceMatch::Name) ++sameName;
    if (match == DeviceMatch::ServiceOnly) ++otherBms;

    const bool eligible = match == DeviceMatch::Name ||
                          (match == DeviceMatch::ServiceOnly && (BMS_ALLOW_SERVICE_ONLY || sizeof(BMS_NAME) == 1));
    if (!eligible) continue;
    if (best == nullptr || match > bestMatch || (match == bestMatch && device->getRSSI() > best->getRSSI())) {
      best = device;
      bestMatch = match;
    }
  }
  LOG("SCAN", "%d dispositivi, %u col nome cercato, %u altri con FF00", results.getCount(), sameName, otherBms);

  if (best == nullptr) {
    scan->clearResults();
    return otherBms > 0 ? "Visto un BMS con altro nome" : "BMS non trovato";
  }
  if (sameName > 1) LOG("SCAN", "ATTENZIONE: %u BMS omonimi, scelgo il segnale piu' forte", sameName);

  address = best->getAddress();
  char text[12];
  maskAddress(text, sizeof(text), address.toString().c_str());
  scan->clearResults();  // da qui `best` non e' piu' valido
  xSemaphoreTake(mutex_, portMAX_DELAY);
  shared_.sameNameCount = sameName;
  xSemaphoreGive(mutex_);
  setState(LinkState::Found, text);
  vTaskDelay(pdMS_TO_TICKS(500));  // il tempo di leggerlo sul display
  return nullptr;
}

const char* BmsBleClient::connectAndSubscribe(const NimBLEAddress& address) {
  setState(LinkState::Connecting);
  disconnected_ = false;
  if (!client_->connect(address)) {
    LOG("RETE", "connessione fallita, codice %d", client_->getLastError());
    disconnected_ = true;
    return "Connessione fallita";
  }
  LOG("RETE", "connesso, MTU %u", client_->getMTU());

  NimBLERemoteService* service = client_->getService(kService);
  if (service == nullptr) return "Servizio FF00 assente";
  NimBLERemoteCharacteristic* rx = service->getCharacteristic(kNotify);
  tx_ = service->getCharacteristic(kWrite);
  LOG("RETE", "FF01 %s, notifiche %s; FF02 %s, scrittura con risposta %s, senza %s", rx ? "presente" : "assente",
      rx && rx->canNotify() ? "si" : "no", tx_ ? "presente" : "assente", tx_ && tx_->canWrite() ? "si" : "no",
      tx_ && tx_->canWriteNoResponse() ? "si" : "no");
  if (rx == nullptr || !rx->canNotify()) return "Notifiche FF01 assenti";
  if (tx_ == nullptr || !(tx_->canWriteNoResponse() || tx_->canWrite())) return "Scrittura FF02 assente";

  xQueueReset(notifications_);
  assembler_.reset();
  dataLog_.reset();
  cellsLog_.reset();
  errorLog_.reset();
  fragmentLog_.reset();
  const bool subscribed =
      rx->subscribe(true, [this](NimBLERemoteCharacteristic*, uint8_t* data, size_t length, bool) {
        // Task NimBLE: solo copia, nessuna attesa.
        Notification item;
        if (length > sizeof(item.data)) {
          ++droppedNotifications_;
          return;
        }
        item.length = static_cast<uint16_t>(length);
        memcpy(item.data, data, length);
        if (xQueueSend(notifications_, &item, 0) != pdTRUE) ++droppedNotifications_;
      });
  if (!subscribed) return "Iscrizione a FF01 fallita";
  setState(LinkState::WaitingData);
  return nullptr;
}

const char* BmsBleClient::exchangeData() {
  Notification item;
  const uint32_t start = millis();
  scheduler_.begin(start);
  while (!disconnected_) {
    if (xQueueReceive(notifications_, &item, pdMS_TO_TICKS(50)) == pdTRUE) {
      handleNotification(item.data, item.length);
      continue;  // prima si svuota la coda, poi si chiede altro
    }
    if (millis() - start >= config::kVictronSettleMs) victron_.service();
    const uint32_t dropped = droppedNotifications_.exchange(0);
    if (dropped > 0) LOG("ERR", "%lu notifiche perse", static_cast<unsigned long>(dropped));

    switch (scheduler_.next(millis())) {
      case PollScheduler::Action::SendBasic: send(jbd::Request::BasicInfo); break;
      case PollScheduler::Action::SendCells: send(jbd::Request::CellVoltages); break;
      case PollScheduler::Action::LinkTimeout:
        LOG("ERR", "nessun dato valido da %lu s, richieste senza risposta: %lu",
            static_cast<unsigned long>(config::kDataTimeoutMs / 1000),
            static_cast<unsigned long>(scheduler_.missedResponses()));
        return "Il BMS non risponde";
      case PollScheduler::Action::None: break;
    }
  }
  LOG("RETE", "disconnesso, codice %d", disconnectReason_.load());
  return "Connessione persa";
}

void BmsBleClient::closeLink() {
  tx_ = nullptr;
  // Un vecchio evento di disconnessione puo' arrivare tardi: conta anche lo
  // stato vero del client, o il BMS resterebbe occupato da noi stessi.
  if (disconnected_ && !client_->isConnected()) return;
  disconnected_ = false;
  client_->disconnect();
  for (int i = 0; i < 60 && !disconnected_; ++i) vTaskDelay(pdMS_TO_TICKS(50));
  if (!disconnected_) LOG("ERR", "il BMS non ha confermato la disconnessione");
}

// Unico punto del firmware che scrive sul BMS: solo richieste di lettura.
void BmsBleClient::send(jbd::Request request) {
  assembler_.reset();  // eventuali resti appartengono a una risposta scaduta
  const bool withResponse = !tx_->canWriteNoResponse();
  if (!tx_->writeValue(jbd::requestBytes(request), jbd::kRequestSize, withResponse) && errorLog_.allow(millis())) {
    LOG("ERR", "invio richiesta 0x%02X fallito", static_cast<unsigned>(request));
  }
}

void BmsBleClient::handleNotification(const uint8_t* data, size_t length) {
  char hex[3 * jbd::kMaxFrame + 1];
  if (fragmentLog_.allow(millis())) {
    formatHex(hex, sizeof(hex), data, length);
    LOG("RAW", "frammento %u byte: %s", static_cast<unsigned>(length), hex);
  }
  assembler_.push(data, length);
  jbd::Frame frame;
  for (;;) {
    const jbd::FrameEvent event = assembler_.next(frame);
    if (event == jbd::FrameEvent::None) return;
    if (event == jbd::FrameEvent::FrameOk) {
      handleFrame(frame);
    } else if (errorLog_.allow(millis())) {
      formatHex(hex, sizeof(hex), data, length);
      LOG("ERR", "frame scartato, %s (altri %lu errori taciuti); ultimo frammento: %s", jbd::toString(event),
          static_cast<unsigned long>(errorLog_.takeSuppressed()), hex);
    }
  }
}

void BmsBleClient::handleFrame(const jbd::Frame& frame) {
  const uint32_t now = millis();
  jbd::DecodeError error;
  if (frame.command() == static_cast<uint8_t>(jbd::Request::BasicInfo)) {
    jbd::BasicInfo info;
    error = jbd::decodeBasicInfo(frame, info);
    if (error == jbd::DecodeError::Ok) {
      scheduler_.onResponse(jbd::Request::BasicInfo, now);
      machine_.onData();
      xSemaphoreTake(mutex_, portMAX_DELAY);
      shared_.basic = info;
      shared_.basicMs = now;
      shared_.hasBasic = true;
      const bool first = shared_.state != LinkState::Connected;
      xSemaphoreGive(mutex_);
      if (first) setState(LinkState::Connected);
      logBasic(frame, info);
      return;
    }
  } else {
    jbd::CellVoltages cells;
    error = jbd::decodeCellVoltages(frame, cells);
    if (error == jbd::DecodeError::Ok) {
      scheduler_.onResponse(jbd::Request::CellVoltages, now);
      xSemaphoreTake(mutex_, portMAX_DELAY);
      shared_.cells = cells;
      shared_.cellsMs = now;
      shared_.hasCells = true;
      xSemaphoreGive(mutex_);
      if (cellsLog_.allow(now)) {
        char text[3 * jbd::kMaxFrame + 1];
        formatHex(text, sizeof(text), frame.raw, frame.size);
        LOG("RAW", "%s", text);
        size_t used = 0;
        for (uint8_t i = 0; i < cells.count && used < sizeof(text); ++i) {
          used += snprintf(text + used, sizeof(text) - used, "%u ", cells.mv[i]);
        }
        LOG("CELLE", "%smV, delta %u mV", text, cells.deltaMv());
      }
      return;
    }
  }
  if (errorLog_.allow(now)) {
    char hex[3 * jbd::kMaxFrame + 1];
    formatHex(hex, sizeof(hex), frame.raw, frame.size);
    LOG("ERR", "frame integro ma non usato, %s: %s", jbd::toString(error), hex);
  }
}

void BmsBleClient::logBasic(const jbd::Frame& frame, const jbd::BasicInfo& info) {
  if (!dataLog_.allow(millis())) return;
  char hex[3 * jbd::kMaxFrame + 1];
  formatHex(hex, sizeof(hex), frame.raw, frame.size);
  LOG("RAW", "%s", hex);
  char volt[12], ampere[12], watt[12], left[12], total[12], temps[8 * jbd::kMaxTemps + 1] = "";
  formatMilli(volt, sizeof(volt), info.voltageMv, 2);
  formatMilli(ampere, sizeof(ampere), info.currentMa, 2, true);
  formatMilli(watt, sizeof(watt), info.powerMw(), 0, true);
  formatMilli(left, sizeof(left), info.remainingMah, 1);
  formatMilli(total, sizeof(total), info.nominalMah, 1);
  for (uint8_t i = 0; i < info.tempCount; ++i) {
    char one[12];
    formatMilli(one, sizeof(one), info.tempDeciC[i] * 100, 1);
    strlcat(temps, i ? "/" : "", sizeof(temps));
    strlcat(temps, one, sizeof(temps));
  }
  LOG("DATI", "SOC %u%%  %s/%s Ah  %s V  %s A (%s)  %s W  %s C", info.socPercent, left, total, volt, ampere,
      toString(flowOf(info.currentMa, config::kIdleCurrentMa)), watt, temps);
  LOG("DATI", "celle %u, cicli %u, MOS carica %s, MOS scarica %s, protezioni 0x%04X", info.cellCount, info.cycles,
      info.fetStatus & 1 ? "on" : "off", info.fetStatus & 2 ? "on" : "off", info.protection);
}

void BmsBleClient::onDisconnect(NimBLEClient*, int reason) {
  disconnectReason_ = reason;
  disconnected_ = true;
}

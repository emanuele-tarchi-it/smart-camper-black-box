#include "VictronListener.h"

#include "Config.h"

bool VictronListener::begin() {
  queue_ = xQueueCreate(16, sizeof(VictronPacket));
  return queue_ != nullptr;
}

void VictronListener::service() {
  if (queue_ == nullptr || !wanted_) {
    stop();
    return;
  }
  NimBLEScan* scan = NimBLEDevice::getScan();
  if (scan->isScanning()) return;
  if (lastStartMs_ != 0 && millis() - lastStartMs_ < config::kVictronRestartMs) return;
  lastStartMs_ = millis();
  scan->setScanCallbacks(this, true);  // anche i ripetuti: i valori cambiano dentro lo stesso annuncio
  scan->setActiveScan(false);
  scan->setMaxResults(0);
  scan->setInterval(config::kVictronIntervalMs);
  scan->setWindow(config::kVictronWindowMs);
  listening_ = scan->start(0);
  if (!listening_) ++failures_;
}

void VictronListener::stop() {
  if (!listening_) return;
  listening_ = false;
  lastStartMs_ = 0;
  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->stop();
  // Come prima, per la ricerca del BMS.
  scan->setScanCallbacks(nullptr, false);
  scan->setMaxResults(0xFF);
  scan->setInterval(0);
  scan->setWindow(0);
}

void VictronListener::onResult(const NimBLEAdvertisedDevice* device) {
  ++packets_;
  if (!device->haveManufacturerData()) return;
  const std::string data = device->getManufacturerData();
  // E1 02 = Victron Energy, 10 = annuncio di prodotto. Gli altri non interessano.
  if (data.size() < 3 || data[0] != '\xE1' || data[1] != '\x02' || data[2] != '\x10') return;
  VictronPacket packet;
  packet.transmitter = static_cast<uint64_t>(device->getAddress());
  packet.length = static_cast<uint8_t>(data.size() < sizeof(packet.data) ? data.size() : sizeof(packet.data));
  memcpy(packet.data, data.data(), packet.length);
  if (xQueueSend(queue_, &packet, 0) != pdTRUE) ++dropped_;
}

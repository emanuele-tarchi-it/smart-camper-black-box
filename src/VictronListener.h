// Ascolta gli annunci Victron. Scansione passiva: non trasmette nulla, non si collega.
//
// La radio e' una sola e la usa il task del BMS: e' lui a chiamare service() e
// stop(). La ricerca e il collegamento del BMS hanno sempre la precedenza.
#pragma once
#include <Arduino.h>
#include <NimBLEDevice.h>
#include <freertos/queue.h>

#include <atomic>

struct VictronPacket {
  uint64_t transmitter;
  uint8_t length;
  uint8_t data[31];  // un annuncio Bluetooth classico non ne contiene di piu'
};

class VictronListener : public NimBLEScanCallbacks {
 public:
  VictronListener() : queue_(nullptr), wanted_(false), packets_(0), dropped_(0), failures_(0), listening_(false), lastStartMs_(0) {}
  bool begin();

  // Dal programma principale.
  void want(bool wanted) { wanted_ = wanted; }
  bool wanted() const { return wanted_; }
  bool receive(VictronPacket& packet) { return queue_ != nullptr && xQueueReceive(queue_, &packet, 0) == pdTRUE; }
  // Annunci Bluetooth di qualsiasi tipo: dice quanto si sta davvero ascoltando.
  uint32_t takePackets() { return packets_.exchange(0); }
  uint32_t takeDropped() { return dropped_.exchange(0); }
  uint32_t takeFailures() { return failures_.exchange(0); }

  // Solo dal task che usa la radio.
  void service();  // avvia, riavvia o ferma l'ascolto secondo want()
  void stop();

 private:
  void onResult(const NimBLEAdvertisedDevice* device) override;  // task NimBLE: solo copia

  QueueHandle_t queue_;
  std::atomic<bool> wanted_;
  std::atomic<uint32_t> packets_;
  std::atomic<uint32_t> dropped_;
  std::atomic<uint32_t> failures_;
  bool listening_;
  uint32_t lastStartMs_;
};

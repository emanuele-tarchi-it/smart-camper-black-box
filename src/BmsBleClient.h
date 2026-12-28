// Collegamento BLE al BMS, in un task separato: scansioni, connessioni e
// attese non fermano mai display e pulsanti.
#pragma once
#include <Arduino.h>
#include <NimBLEDevice.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>

#include <atomic>

#include "BmsSnapshot.h"
#include "LinkMachine.h"
#include "VictronListener.h"

class BmsBleClient : private NimBLEClientCallbacks {
 public:
  explicit BmsBleClient(VictronListener& victron);
  bool begin();
  BmsSnapshot snapshot() const;

 private:
  struct Notification {
    uint16_t length;
    uint8_t data[252];  // MTU predefinita di NimBLE (255) meno 3
  };

  static void taskEntry(void* self);
  void run();

  // Ciascuna restituisce nullptr se e' andata bene, altrimenti il motivo.
  const char* findBms(NimBLEAddress& address);
  const char* connectAndSubscribe(const NimBLEAddress& address);
  const char* exchangeData();
  void closeLink();
  void waitListening(uint32_t ms);

  void send(jbd::Request request);
  void handleNotification(const uint8_t* data, size_t length);
  void handleFrame(const jbd::Frame& frame);
  void logBasic(const jbd::Frame& frame, const jbd::BasicInfo& info);
  void setState(LinkState state, const char* detail = "", uint32_t retryAtMs = 0);

  void onDisconnect(NimBLEClient* client, int reason) override;

  // Condiviso con l'interfaccia, protetto da mutex.
  mutable SemaphoreHandle_t mutex_;
  BmsSnapshot shared_;

  // Riempito dal task NimBLE, svuotato dal nostro task.
  QueueHandle_t notifications_;
  std::atomic<uint32_t> droppedNotifications_;
  std::atomic<bool> disconnected_;
  std::atomic<int> disconnectReason_;

  // Da qui in giu' usa solo il nostro task.
  VictronListener& victron_;
  NimBLEClient* client_;
  NimBLERemoteCharacteristic* tx_;
  jbd::FrameAssembler assembler_;
  PollScheduler scheduler_;
  LinkMachine machine_;
  LogThrottle dataLog_;
  LogThrottle cellsLog_;
  LogThrottle errorLog_;
  LogThrottle fragmentLog_;
  uint32_t scans_;
};

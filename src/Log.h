// Log seriale: una riga per evento, con i secondi dall'avvio.
#pragma once
#include <Arduino.h>

#define LOG(tag, format, ...) \
  Serial.printf("[%8.2f] %-5s " format "\n", millis() / 1000.0, tag, ##__VA_ARGS__)

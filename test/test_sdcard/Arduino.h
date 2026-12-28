// Quel poco di Arduino che serve a compilare src/SdCard.cpp su PC.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string>

inline unsigned long millis() { return 0; }
struct FakeSerial {
  template <typename... Args>
  void printf(const char*, Args...) { ++lines; }
  int lines = 0;
};
extern FakeSerial Serial;

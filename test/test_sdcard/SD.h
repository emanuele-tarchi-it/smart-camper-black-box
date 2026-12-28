// microSD finta che imita libraries/FS/src/vfs_api.cpp di Arduino-ESP32 2.0.17.
// In particolare size() di un file che non esisteva all'apertura restituisce
// memoria non inizializzata (qui kGarbage) finche' non si scrive.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <map>
#include <memory>
#include <string>

#include "SPI.h"

#define FILE_READ "r"
#define FILE_APPEND "a"
enum { CARD_NONE, CARD_SDHC };
const size_t kGarbage = 0x3FFB1234;

struct FakeSd;

class File {
 public:
  File() : card_(nullptr), at_(0), stat_(0), written_(false) {}
  File(FakeSd* card, const std::string& name, size_t stat) : card_(card), name_(name), at_(0), stat_(stat), written_(false) {}
  explicit operator bool() const { return card_ != nullptr; }
  size_t size() const;
  size_t position() const { return at_; }
  size_t write(const uint8_t* data, size_t length);
  size_t readBytes(char* data, size_t length);
  size_t read(uint8_t* data, size_t length) { return readBytes(reinterpret_cast<char*>(data), length); }
  bool seek(uint32_t to) {
    if (card_ == nullptr) return false;
    at_ = to;
    return true;
  }
  void close() { card_ = nullptr; }

 private:
  FakeSd* card_;
  std::string name_;
  size_t at_, stat_;
  bool written_;
};

struct FakeSd {
  std::map<std::string, std::string> files;
  bool present = true, folder = false;
  size_t room = SIZE_MAX;  // byte ancora scrivibili

  bool begin(int, FakeSpi&, uint32_t) { return present; }
  void end() {}
  int cardType() { return present ? CARD_SDHC : CARD_NONE; }
  bool exists(const char* name) { return present && (files.count(name) > 0 || (folder && std::string(name) == "/scbb")); }
  bool mkdir(const char*) { return folder = present; }
  bool remove(const char* name) { return present && files.erase(name) > 0; }
  File open(const char* name, const char* mode) {
    const bool found = files.count(name) > 0;
    if (!present || !folder || (!found && mode[0] == 'r')) return File();
    if (!found) files[name] = "";
    return File(this, name, found ? files[name].size() : kGarbage);
  }
};
extern FakeSd SD;

inline size_t File::size() const { return card_ == nullptr ? 0 : written_ ? card_->files[name_].size() : stat_; }
inline size_t File::write(const uint8_t* data, size_t length) {
  if (card_ == nullptr || !card_->present) return 0;
  const size_t count = length < card_->room ? length : card_->room;
  card_->room -= count;
  card_->files[name_].append(reinterpret_cast<const char*>(data), count);
  written_ = true;
  return count;
}
inline size_t File::readBytes(char* data, size_t length) {
  if (card_ == nullptr || !card_->present) return 0;
  const std::string& file = card_->files[name_];
  if (at_ > file.size()) return 0;
  const size_t count = file.size() - at_ < length ? file.size() - at_ : length;
  memcpy(data, file.data() + at_, count);
  at_ += count;
  return count;
}

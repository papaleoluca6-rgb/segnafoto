// Alphabetical list of names (photos of one album or album folders). Fixed RAM, no heap.
#pragma once
#include <stddef.h>
#include <stdint.h>

class NameList {
 public:
  static const uint16_t kMaxItems = 200;  // ~190 photos fit the 32 MB PCB flash
  static const uint8_t kNameMax = 40;     // longer names are skipped

  void clear() { count_ = 0; }
  bool add(const char* name);             // false if full or name too long
  void sort();                            // case insensitive ASCII order
  uint16_t count() const { return count_; }
  const char* at(uint16_t i) const { return i < count_ ? names_[i] : ""; }
  int find(const char* name) const;       // -1 if missing
  uint16_t next(uint16_t i) const { return count_ ? (uint16_t)((i + 1) % count_) : 0; }

  // True if name ends with ext (case insensitive), e.g. ".sf6".
  static bool has_ext(const char* name, const char* ext);
  static int compare(const char* a, const char* b);

 private:
  uint16_t count_ = 0;
  char names_[kMaxItems][kNameMax + 1];
};

#include "photo_list.h"

#include <string.h>

static char lower(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c; }

int NameList::compare(const char* a, const char* b) {
  while (*a && *b) {
    char x = lower(*a++), y = lower(*b++);
    if (x != y) return (unsigned char)x < (unsigned char)y ? -1 : 1;
  }
  if (*a) return 1;
  if (*b) return -1;
  return 0;
}

bool NameList::has_ext(const char* name, const char* ext) {
  size_t n = strlen(name), e = strlen(ext);
  if (n < e) return false;
  return compare(name + n - e, ext) == 0;
}

bool NameList::add(const char* name) {
  size_t n = strlen(name);
  if (count_ >= kMaxItems || n == 0 || n > kNameMax) return false;
  memcpy(names_[count_], name, n + 1);
  count_++;
  return true;
}

void NameList::sort() {
  char tmp[kNameMax + 1];
  for (uint16_t i = 1; i < count_; i++) {
    memcpy(tmp, names_[i], sizeof(tmp));
    int j = (int)i - 1;
    while (j >= 0 && compare(names_[j], tmp) > 0) {
      memcpy(names_[j + 1], names_[j], sizeof(tmp));
      j--;
    }
    memcpy(names_[j + 1], tmp, sizeof(tmp));
  }
}

int NameList::find(const char* name) const {
  for (uint16_t i = 0; i < count_; i++)
    if (compare(names_[i], name) == 0) return i;
  return -1;
}

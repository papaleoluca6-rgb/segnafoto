// Reading statistics and persisted device state (one POD blob, CRC protected).
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace stats {

const uint32_t kMagic = 0x53465354;  // "SFST"
const uint16_t kVersion = 2;  // 2: book_start_page
const size_t kTitleMax = 32;
const int32_t kNoDay = -2147483647 - 1;
const uint16_t kNoPage = 0xFFFF;

struct SavedState {
  uint32_t magic;
  uint16_t version;
  uint16_t size;
  // Reading stats
  int32_t last_read_day;   // local day of the last session, kNoDay if none
  uint32_t today_s;        // seconds read on last_read_day
  uint32_t total_s;        // all books
  uint32_t book_s;         // current book, read since tracking started
  uint16_t streak_days;    // consecutive days ending at last_read_day
  uint16_t reading_days;   // number of days with at least one session
  uint16_t book_pages;     // 0 = unknown
  uint16_t book_page;      // last page received
  uint16_t book_start_page;  // first page received for this book, kNoPage if none
  char book_title[kTitleMax + 1];
  // Clock and UI
  int8_t pad0;
  int16_t tz_offset_min;
  uint8_t album;           // 0 = main FOTO/ folder
  uint8_t locked;          // user lock on the current photo
  uint16_t photo;          // index in the current album
  uint16_t pad1;
  uint32_t crc;            // CRC-32 of everything above
};

struct View {
  uint16_t today_min;
  uint16_t streak_days;    // 0 if the streak is broken
  uint32_t book_min;
  uint32_t total_min;
  uint16_t avg_min;        // per reading day
  int32_t remaining_min;   // -1 if unknown
  uint8_t goal_pct;        // 0..100
};

void reset(SavedState* s);
void seal(SavedState* s);                 // updates crc
bool is_valid(const SavedState* s);

// Adds a finished session read on local day `day`.
void add_session(SavedState* s, int32_t day, uint32_t seconds);

// Session read while the clock is not set: totals only, no day/streak.
void add_untimed(SavedState* s, uint32_t seconds);

// SET_BOOK. A different title starts a new book: the first page received becomes the
// tracking start and the book time restarts. Same title: only pages/last page change.
void set_book(SavedState* s, uint16_t pages, uint16_t page, const char* title, size_t title_len);

View view(const SavedState* s, int32_t today, uint16_t goal_min);

}  // namespace stats

#include "stats.h"

#include <string.h>

#include "crc32.h"

namespace stats {

// No hidden padding: the CRC covers every byte that is saved.
static_assert(offsetof(SavedState, crc) + sizeof(uint32_t) == sizeof(SavedState),
              "SavedState has padding");

static uint32_t body_crc(const SavedState* s) {
  return crc32_update(0, (const uint8_t*)s, offsetof(SavedState, crc));
}

void reset(SavedState* s) {
  memset(s, 0, sizeof(*s));
  s->magic = kMagic;
  s->version = kVersion;
  s->size = (uint16_t)sizeof(SavedState);
  s->last_read_day = kNoDay;
  s->book_start_page = kNoPage;
  seal(s);
}

void seal(SavedState* s) { s->crc = body_crc(s); }

bool is_valid(const SavedState* s) {
  return s->magic == kMagic && s->version == kVersion && s->size == sizeof(SavedState) &&
         s->crc == body_crc(s);
}

void add_session(SavedState* s, int32_t day, uint32_t seconds) {
  if (seconds == 0) return;
  if (s->last_read_day == day) {
    s->today_s += seconds;
  } else {
    if (s->last_read_day != kNoDay && day == s->last_read_day + 1) {
      s->streak_days++;
    } else if (s->last_read_day == kNoDay || day > s->last_read_day) {
      s->streak_days = 1;
    } else {
      // Clock went backwards (time set later): count only the totals.
      s->total_s += seconds;
      s->book_s += seconds;
      return;
    }
    s->last_read_day = day;
    s->today_s = seconds;
    s->reading_days++;
  }
  s->total_s += seconds;
  s->book_s += seconds;
}

void add_untimed(SavedState* s, uint32_t seconds) {
  s->total_s += seconds;
  s->book_s += seconds;
}

void set_book(SavedState* s, uint16_t pages, uint16_t page, const char* title, size_t title_len) {
  if (title_len > kTitleMax) title_len = kTitleMax;
  char t[kTitleMax + 1];
  memcpy(t, title, title_len);
  t[title_len] = '\0';
  if (strcmp(t, s->book_title) != 0 || s->book_start_page == kNoPage) {
    s->book_s = 0;
    s->book_start_page = page;
    memcpy(s->book_title, t, title_len + 1);
  }
  s->book_pages = pages;
  s->book_page = page;
}

View view(const SavedState* s, int32_t today, uint16_t goal_min) {
  View v;
  memset(&v, 0, sizeof(v));
  bool read_today = s->last_read_day != kNoDay && s->last_read_day == today;
  bool streak_alive = s->last_read_day != kNoDay &&
                      (s->last_read_day == today || s->last_read_day == today - 1);
  v.today_min = read_today ? (uint16_t)(s->today_s / 60) : 0;
  v.streak_days = streak_alive ? s->streak_days : 0;
  v.book_min = s->book_s / 60;
  v.total_min = s->total_s / 60;
  v.avg_min = s->reading_days ? (uint16_t)(v.total_min / s->reading_days) : 0;
  v.remaining_min = -1;
  // Speed = pages read since tracking started / time read since then.
  if (s->book_start_page != kNoPage && s->book_page > s->book_start_page &&
      s->book_pages > s->book_page && s->book_s > 0) {
    uint64_t rem_s = (uint64_t)(s->book_pages - s->book_page) * s->book_s /
                     (s->book_page - s->book_start_page);
    v.remaining_min = (int32_t)(rem_s / 60);
  }
  if (goal_min > 0) {
    const uint32_t kFull = 100;  // percent
    uint32_t pct = (uint32_t)v.today_min * kFull / goal_min;
    v.goal_pct = (uint8_t)(pct > kFull ? kFull : pct);
  }
  return v;
}

}  // namespace stats

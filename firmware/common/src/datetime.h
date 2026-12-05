// Calendar helpers (proleptic Gregorian, no time zone database).
#pragma once
#include <stdint.h>

namespace dt {

const int32_t kSecondsPerDay = 86400;

// Local day number since 1970-01-01 for a UTC unix time and a zone offset in minutes.
int32_t local_day(uint32_t unix_utc, int16_t tz_offset_min);

void civil_from_days(int32_t days, int32_t* year, uint8_t* month, uint8_t* day);

// Writes "YYYY-MM-DD" + NUL (11 bytes).
void format_iso_date(int32_t days, char* out11);

}  // namespace dt

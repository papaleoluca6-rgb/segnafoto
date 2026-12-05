#include "datetime.h"

namespace dt {

int32_t local_day(uint32_t unix_utc, int16_t tz_offset_min) {
  int64_t t = (int64_t)unix_utc + (int64_t)tz_offset_min * 60;
  int64_t d = t / kSecondsPerDay;
  if (t < 0 && (t % kSecondsPerDay) != 0) d -= 1;  // floor
  return (int32_t)d;
}

// Algorithm "civil_from_days" by Howard Hinnant (public domain).
void civil_from_days(int32_t days, int32_t* year, uint8_t* month, uint8_t* day) {
  int32_t z = days + 719468;
  int32_t era = (z >= 0 ? z : z - 146096) / 146097;
  uint32_t doe = (uint32_t)(z - era * 146097);
  uint32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  int32_t y = (int32_t)yoe + era * 400;
  uint32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  uint32_t mp = (5 * doy + 2) / 153;
  uint32_t d = doy - (153 * mp + 2) / 5 + 1;
  uint32_t m = mp < 10 ? mp + 3 : mp - 9;
  *year = y + (m <= 2 ? 1 : 0);
  *month = (uint8_t)m;
  *day = (uint8_t)d;
}

static void put_num(char* p, uint32_t v, int digits) {
  for (int i = digits - 1; i >= 0; i--) {
    p[i] = (char)('0' + v % 10);
    v /= 10;
  }
}

void format_iso_date(int32_t days, char* out11) {
  int32_t y;
  uint8_t m, d;
  civil_from_days(days, &y, &m, &d);
  if (y < 0) y = 0;
  put_num(out11, (uint32_t)y, 4);
  out11[4] = '-';
  put_num(out11 + 5, m, 2);
  out11[7] = '-';
  put_num(out11 + 8, d, 2);
  out11[10] = '\0';
}

}  // namespace dt

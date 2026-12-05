#include "strip_render.h"

#include <stdio.h>
#include <string.h>

#include "canvas4.h"

namespace strip {

void format_duration(uint32_t minutes, char* out, size_t n) {
  if (minutes < 60) {
    snprintf(out, n, "%lu min", (unsigned long)minutes);
  } else {
    snprintf(out, n, "%lu h %02lu", (unsigned long)(minutes / 60), (unsigned long)(minutes % 60));
  }
}

void render(uint8_t* buf, const Info& info, const Style& st) {
  Canvas4 c(buf, kWidth, kHeight);
  c.fill(st.background);

  const int margin = 8;
  const int line_h = Canvas4::kGlyphH * st.scale;
  char a[16], b[16], line[64];

  // Line 1: today and streak, right side: lock + battery.
  format_duration(info.view.today_min, a, sizeof(a));
  snprintf(line, sizeof(line), "Oggi %s  Serie %u gg", a, (unsigned)info.view.streak_days);
  c.text(margin, 4, line, st.text, st.scale);
  line[0] = '\0';
  if (info.locked) strcat(line, "Bloc ");
  if (info.battery_pct <= 100) {
    snprintf(b, sizeof(b), "%u%%", (unsigned)info.battery_pct);
    strcat(line, b);
  }
  if (line[0]) c.text(kWidth - margin - Canvas4::text_width(line, st.scale), 4, line, st.text, st.scale);

  // Line 2: book total and estimated time to finish.
  int y2 = 4 + line_h + 6;
  format_duration(info.view.book_min, a, sizeof(a));
  snprintf(line, sizeof(line), "Libro %s", a);
  int x = c.text(margin, y2, line, st.text, st.scale);
  if (info.view.remaining_min >= 0) {
    format_duration((uint32_t)info.view.remaining_min, a, sizeof(a));
    snprintf(line, sizeof(line), "  Fine tra ~%s", a);
    c.text(x, y2, line, st.text, st.scale);
  }

  // Goal bar along the bottom edge.
  if (info.goal_min > 0) {
    int bar_y = kHeight - 12;
    int bar_w = kWidth - 2 * margin;
    c.rect(margin, bar_y, bar_w, 8, st.text);
    int fill_w = (bar_w - 2) * info.view.goal_pct / 100;
    c.fill_rect(margin + 1, bar_y + 1, fill_w, 6,
                info.view.goal_pct >= 100 ? st.bar_done : st.bar);
  }
}

}  // namespace strip

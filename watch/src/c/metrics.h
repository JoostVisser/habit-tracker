// The sizes that depend on the app's text size: fonts, rows, and what has to move for them. Pure:
// screen pixels. The rest of the geometry is the same at every size (layout.h, month_layout.h).
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
  // Fonts: Gothic Bold.
  int16_t name_size;    // names, cut with "…" where they don't fit
  int16_t name_above;   // how far a name's capitals reach above their baseline
  int16_t line_size;    // streaks, messages and the month's other texts
  int16_t small_size;   // the day letters, and a centred line that is too wide
  int16_t line_above;   // how far a line's capitals reach above their baseline
  int16_t letters_above; // the day letters' box, from their baseline
  int16_t widest_line;  // a centred line wider than this is drawn in the small font

  // The list.
  int16_t row_height;
  int16_t selected_height;
  int16_t safe_bottom;     // the selected row ends here at the latest
  // The same below the header's dots; a shorter list is placed by the lower of the two. A list whose title
  // needs the room ends lower: see lowest_bar() in layout.c.
  int16_t dots_safe_bottom;
  int16_t name_baseline;   // from the row's top
  int16_t selected_name_baseline; // the same in a selected row; it moves there as the row grows
  int16_t markers_y;       // the centre line of a selected row's markers, from its top
  int16_t letters_baseline; // from that centre line: midway between today's marker and its bar
  int16_t bar_top;          // from there too
  bool names_go_first;      // a name that fits its line alone is never cut for its streak
  int16_t title_count_max;  // more habits leave no room for the title
  // Without habits: the title and the two lines of the hint, their ink in the middle of the screen.
  int16_t empty_title_baseline;
  int16_t empty_hint_baseline; // the first line's

  // The month view.
  int16_t month_name_baseline;
  int16_t month_name_width;       // what the edge leaves at its height
  int16_t month_title_baseline;
  int16_t month_text_half_width;  // of its widest line
  int16_t month_summary_baseline; // the line below the days
} Metrics;

extern const Metrics METRICS_SMALLER;
extern const Metrics METRICS_REGULAR;
extern const Metrics METRICS_LARGER;

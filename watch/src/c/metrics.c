#include "metrics.h"

#include "screen.h"

const Metrics METRICS_SMALLER = {
    .name_size = 18,
    .name_above = 11,
    .line_size = 18,
    .small_size = 14,
    .line_above = 11,
    .letters_above = 11,
    .widest_line = SCREEN_WIDTH, // every line fits
    .row_height = 28,
    .selected_height = 66,
    .safe_bottom = 214,
    .dots_safe_bottom = 214,
    .name_baseline = 21,
    .markers_y = 38,
    .letters_baseline = 19,
    .bar_top = 21,
    .title_count_max = 3,
    .empty_date_baseline = 157,
    .empty_hint_y = 169,
    .month_name_baseline = 37,
    .month_name_width = 134,
    .month_title_baseline = 63,
    .month_text_half_width = 77, // "Streak 1365, best 1365" is 153 px
    .month_summary_baseline = 232,
};

const Metrics METRICS_REGULAR = {
    .name_size = 24,
    .name_above = 14,
    .line_size = 24,
    .small_size = 18,
    .line_above = 14,
    .letters_above = 13,
    .widest_line = 162, // what the circle leaves at the month's last line
    .row_height = 32,
    .selected_height = 72,
    .safe_bottom = 212, // 4 px above a notice
    .dots_safe_bottom = 226, // three rows fit above the last habit's bar
    .name_baseline = 24,
    .markers_y = 40,
    .letters_baseline = 21,
    .bar_top = 23,
    .title_count_max = 2,
    .empty_date_baseline = 159,
    .empty_hint_y = 168,
    .month_name_baseline = 37,
    .month_name_width = 124,
    .month_title_baseline = 61, // away from the day letters: nearly midway between them and the name
    .month_text_half_width = 81,
    .month_summary_baseline = 231,
};

// Only the names are larger than at the regular size: a streak or a line of the month view would
// take too much of the round screen.
const Metrics METRICS_LARGER = {
    .name_size = 28,
    .name_above = 18,
    .line_size = 24,
    .small_size = 18,
    .line_above = 14,
    .letters_above = 13,
    .widest_line = 162,
    .row_height = 38, // with the selected one, three rows fill the list exactly
    .selected_height = 82,
    .safe_bottom = 212,
    .dots_safe_bottom = 212,
    .name_baseline = 29,
    .markers_y = 51,
    .letters_baseline = 21,
    .bar_top = 23,
    .names_go_first = true,
    .title_count_max = 2,
    .empty_date_baseline = 159,
    .empty_hint_y = 168,
    .month_name_baseline = 40,
    .month_name_width = 120,
    .month_title_baseline = 63,
    .month_text_half_width = 81,
    .month_summary_baseline = 231,
};

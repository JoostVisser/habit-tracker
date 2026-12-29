#include "metrics.h"

const Metrics METRICS_NORMAL = {
    .text_size = 18,
    .small_size = 14,
    .text_above = 11,
    .letters_above = 11,
    .widest_line = 260, // the screen's width: every line fits
    .row_height = 28,
    .selected_height = 66,
    .safe_bottom = 214,
    .name_baseline = 21,
    .markers_y = 38,
    .letters_baseline = 19,
    .bar_top = 21,
    .title_count_max = 3,
    .empty_date_baseline = 157,
    .empty_hint_y = 169,
    .month_name_width = 134,
    .month_text_half_width = 77, // "Streak 1365, best 1365" is 153 px
    .month_summary_baseline = 232,
};

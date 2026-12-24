#include "check.h"
#include "days.h"

static void check_dates(int32_t day, const char *iso, const char *header) {
  char text[ISO_DATE_SIZE];
  format_iso_date(day, text);
  CHECK_STR(text, iso);
  CHECK_INT(parse_iso_date(iso), day);
  char label[HEADER_DATE_SIZE];
  format_header_date(day, label);
  CHECK_STR(label, header);
}

static void check_months(int32_t day, int32_t today, const char *name, int32_t start,
                         int32_t next) {
  char text[MONTH_TEXT_SIZE];
  format_month(day, today, text);
  CHECK_STR(text, name);
  CHECK_INT(month_start(day), start);
  CHECK_INT(next_month_start(day), next);
}

int main(void) {
  CHECK_INT(day_number(1970, 1, 1), 0);
  CHECK_INT(day_number(2026, 12, 18), 20805);
  CHECK_INT(day_number(2028, 2, 29), 21243);

  // The habit day changes at 04:00.
  CHECK_INT(habit_day(2026, 12, 19, 3), day_number(2026, 12, 18));
  CHECK_INT(habit_day(2026, 12, 19, 4), day_number(2026, 12, 19));
  CHECK_INT(habit_day(2027, 1, 1, 3), day_number(2026, 12, 31));

  check_dates(20805, "2026-12-18", "FRI 18 DEC");
  check_dates(21243, "2028-02-29", "TUE 29 FEB");
  check_dates(day_number(2027, 1, 3), "2027-01-03", "SUN 3 JAN");

  CHECK_INT(weekday_letter(20805), 'F');

  // A month in another year than today's has its year.
  int32_t new_year = day_number(2027, 1, 1);
  check_months(20805, 20805, "December", day_number(2026, 12, 1), new_year);
  check_months(new_year - 1, 20805, "December", day_number(2026, 12, 1), new_year);
  check_months(new_year - 1, new_year, "December 2026", day_number(2026, 12, 1), new_year);
  check_months(new_year, new_year, "January", new_year, day_number(2027, 2, 1));
  check_months(day_number(2026, 9, 30), new_year, "September 2026", day_number(2026, 9, 1),
               day_number(2026, 10, 1));
  check_months(day_number(2027, 1, 31), new_year, "January", new_year, day_number(2027, 2, 1));
  check_months(day_number(2028, 2, 1), new_year, "February 2028", day_number(2028, 2, 1),
               day_number(2028, 3, 1));

  for (int32_t day = 0; day < 65536; day++) {
    Date date = date_from_day(day);
    if (day_number(date.year, date.month, date.day) != day) {
      CHECK_INT(day_number(date.year, date.month, date.day), day);
      break;
    }
  }
  return checks_done("days");
}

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

  for (int32_t day = 0; day < 65536; day++) {
    Date date = date_from_day(day);
    if (day_number(date.year, date.month, date.day) != day) {
      CHECK_INT(day_number(date.year, date.month, date.day), day);
      break;
    }
  }
  return checks_done("days");
}

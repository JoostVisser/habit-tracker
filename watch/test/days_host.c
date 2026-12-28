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

static void check_day(int32_t day, int32_t today, const char *expected) {
  char text[DAY_TEXT_SIZE];
  format_day(day, today, text);
  CHECK_STR(text, expected);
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

  // A week from Monday, Saturday and Sunday: its letters, and where Friday the 18th to Thursday are.
  const int starts[] = {0, 5, 6};
  const char *const letters[] = {"MTWTFSS", "SSMTWTF", "SMTWTFS"};
  const int places[][7] = {{4, 5, 6, 0, 1, 2, 3}, {6, 0, 1, 2, 3, 4, 5}, {5, 6, 0, 1, 2, 3, 4}};
  for (int s = 0; s < 3; s++) {
    for (int k = 0; k < 7; k++) {
      CHECK_INT(week_letter(k, starts[s]), letters[s][k]);
      CHECK_INT(week_place(20805 + k, starts[s]), places[s][k]);
      CHECK_INT(week_letter(places[s][k], starts[s]), weekday_letter(20805 + k));
    }
  }

  check_day(20805, 20805, "Today, 18 Dec");
  check_day(20804, 20805, "Yesterday, 17 Dec");
  check_day(20803, 20805, "Wed 16 Dec");
  check_day(day_number(2026, 12, 6), 20805, "Sun 6 Dec");
  check_day(day_number(2026, 12, 31), day_number(2027, 1, 1), "Yesterday, 31 Dec");
  check_day(day_number(2026, 12, 30), day_number(2027, 1, 1), "Wed 30 Dec 2026");
  check_day(day_number(2025, 12, 19), 20805, "Fri 19 Dec 2025");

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

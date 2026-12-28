#include "days.h"

#include <stdio.h>
#include <string.h>

static const char WEEKDAYS[] = "MONTUEWEDTHUFRISATSUN";
static const char MONTHS[] = "JANFEBMARAPRMAYJUNJULAUGSEPOCTNOVDEC";
static const char *const MONTH_NAMES[] = {"January",   "February", "March",    "April",
                                          "May",       "June",     "July",     "August",
                                          "September", "October",  "November", "December"};

static void put_digits(char *out, int value, int width);
static int read_digits(const char *in, int width);

int32_t habit_day(int year, int month, int day, int hour) {
  return day_number(year, month, day) - (hour < ROLLOVER_HOUR ? 1 : 0);
}

// Howard Hinnant's days_from_civil: years start in March, so the leap day comes last.
int32_t day_number(int year, int month, int day) {
  year -= month <= 2;
  int32_t era = (year >= 0 ? year : year - 399) / 400;
  int32_t year_of_era = year - era * 400;
  int32_t day_of_year = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
  int32_t day_of_era = year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + day_of_year;
  return era * 146097 + day_of_era - 719468;
}

// Hinnant's civil_from_days, the inverse of day_number.
Date date_from_day(int32_t day) {
  day += 719468;
  int32_t era = (day >= 0 ? day : day - 146096) / 146097;
  int32_t day_of_era = day - era * 146097;
  int32_t year_of_era =
      (day_of_era - day_of_era / 1460 + day_of_era / 36524 - day_of_era / 146096) / 365;
  int32_t day_of_year = day_of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);
  int32_t shifted_month = (5 * day_of_year + 2) / 153;
  int month = shifted_month + (shifted_month < 10 ? 3 : -9);
  return (Date){
      .year = year_of_era + era * 400 + (month <= 2 ? 1 : 0),
      .month = month,
      .day = day_of_year - (153 * shifted_month + 2) / 5 + 1,
  };
}

int weekday(int32_t day) {
  int32_t w = (day + 3) % 7; // 1970-01-01 was a Thursday
  return w < 0 ? w + 7 : w;
}

char weekday_letter(int32_t day) {
  return WEEKDAYS[3 * weekday(day)];
}

int week_place(int32_t day, int week_start) {
  return (weekday(day) - week_start + 7) % 7;
}

char week_letter(int place, int week_start) {
  return WEEKDAYS[3 * ((week_start + place) % 7)];
}

void format_iso_date(int32_t day, char out[ISO_DATE_SIZE]) {
  Date date = date_from_day(day);
  put_digits(out, date.year, 4);
  out[4] = '-';
  put_digits(out + 5, date.month, 2);
  out[7] = '-';
  put_digits(out + 8, date.day, 2);
  out[10] = '\0';
}

int32_t parse_iso_date(const char *date) {
  return day_number(read_digits(date, 4), read_digits(date + 5, 2), read_digits(date + 8, 2));
}

void format_header_date(int32_t day, char out[HEADER_DATE_SIZE]) {
  Date date = date_from_day(day);
  char *p = out;
  memcpy(p, WEEKDAYS + 3 * weekday(day), 3);
  p += 3;
  *p++ = ' ';
  int digits = date.day < 10 ? 1 : 2;
  put_digits(p, date.day, digits);
  p += digits;
  *p++ = ' ';
  memcpy(p, MONTHS + 3 * (date.month - 1), 3);
  p[3] = '\0';
}

int32_t month_start(int32_t day) {
  return day - date_from_day(day).day + 1;
}

int32_t next_month_start(int32_t day) {
  // Day 32 of any month is in the next one.
  return month_start(month_start(day) + 31);
}

void format_day(int32_t day, int32_t today, char out[DAY_TEXT_SIZE]) {
  static const char *const NAMES[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
  Date date = date_from_day(day);
  const char *month = MONTH_NAMES[date.month - 1];
  if (day == today) {
    snprintf(out, DAY_TEXT_SIZE, "Today, %d %.3s", date.day, month);
  } else if (day == today - 1) {
    snprintf(out, DAY_TEXT_SIZE, "Yesterday, %d %.3s", date.day, month);
  } else if (date.year == date_from_day(today).year) {
    snprintf(out, DAY_TEXT_SIZE, "%s %d %.3s", NAMES[weekday(day)], date.day, month);
  } else {
    snprintf(out, DAY_TEXT_SIZE, "%s %d %.3s %d", NAMES[weekday(day)], date.day, month, date.year);
  }
}

void format_month(int32_t day, int32_t today, char out[MONTH_TEXT_SIZE]) {
  Date date = date_from_day(day);
  const char *name = MONTH_NAMES[date.month - 1];
  if (date.year == date_from_day(today).year) {
    strcpy(out, name);
  } else {
    snprintf(out, MONTH_TEXT_SIZE, "%s %d", name, date.year);
  }
}

static void put_digits(char *out, int value, int width) {
  for (int i = width - 1; i >= 0; i--) {
    out[i] = (char)('0' + value % 10);
    value /= 10;
  }
}

static int read_digits(const char *in, int width) {
  int value = 0;
  for (int i = 0; i < width; i++) value = value * 10 + (in[i] - '0');
  return value;
}

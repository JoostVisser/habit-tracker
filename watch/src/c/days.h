// Day numbers and the habit date. Pure: no SDK, no allocation.
// A day number is days since 1970-01-01; a habit day runs from 04:00 to 04:00 local time.
#pragma once
#include <stdint.h>

#define WEEK_DAYS 7

#define ROLLOVER_HOUR 4
#define ISO_DATE_SIZE 11    // "2026-12-18" and its terminator
#define HEADER_DATE_SIZE 11 // "FRI 18 DEC" and its terminator
#define DAY_TEXT_SIZE 18    // "Yesterday, 17 Dec" and its terminator
#define MONTH_TEXT_SIZE 15  // "September 2026" and its terminator

typedef struct {
  int year;
  int month; // 1-12
  int day;   // 1-31
} Date;

int32_t day_number(int year, int month, int day);
Date date_from_day(int32_t day);
// The habit day of a local date and time.
int32_t habit_day(int year, int month, int day, int hour);
// 0 = Monday ... 6 = Sunday.
int weekday(int32_t day);
char weekday_letter(int32_t day);
// The day's column, 0 to 6, in a week that starts on this weekday.
int week_place(int32_t day, int week_start);
// The letter above that column.
char week_letter(int place, int week_start);
void format_iso_date(int32_t day, char out[ISO_DATE_SIZE]);
int32_t parse_iso_date(const char *date);
void format_header_date(int32_t day, char out[HEADER_DATE_SIZE]);
// The first day of the month that `day` is in, and of the one after it.
int32_t month_start(int32_t day);
int32_t next_month_start(int32_t day);
// "Today, 18 Dec", "Yesterday, 17 Dec", "Wed 16 Dec", or "Wed 16 Dec 2025" when that isn't today's
// year.
void format_day(int32_t day, int32_t today, char out[DAY_TEXT_SIZE]);
// The month that `day` is in: "December", or "December 2025" when that isn't today's year.
void format_month(int32_t day, int32_t today, char out[MONTH_TEXT_SIZE]);

// The whole app on a fake of the SDK (fakes/app.h): what a press, a message or the clock does to
// what is stored, shown and felt. The rules are in docs/architecture.md: Month view, Motion and
// Buttons. The tests know main.c only from the outside.
//
// Unless a test says otherwise an earlier run left the sample habits (sample_habits.h), and it is
// Friday 18 December 2026 at 12:00. Their levels that day: Read 1 of 2, Meditate, Stretch and Journal 0 of 2, No
// social media 1 of 1 and Water 1 of 1.
#define ON_NOTICE_Y BY_SHAPE(218, 212) // in the band over the bottom of the list
#define _POSIX_C_SOURCE 200809L // fork
#include <sys/wait.h>
#include <unistd.h>

#include "app.h"
#include "check.h"
#include "shape.h"
#include "storage.h"

#define BACK BUTTON_ID_BACK
#define UP BUTTON_ID_UP
#define SELECT BUTTON_ID_SELECT
#define DOWN BUTTON_ID_DOWN

#define KEY_HEADER 3
#define KEY_HABITS 40
#define KEY_ARCHIVE 20000
#define QUIET_MS 35000
#define INTERRUPTED "Reopen app to restore"
#define SECOND_SIDE 10 // from a habit's key to the one that an import gives it
#define THREE_BUZZES "100 100 100 100 100"
#define SCROLL_PX BY_SHAPE(76, 68) // from the opening screen to the end, with Read selected
#define TEN_END BY_SHAPE(-174, -128) // where the first of ten habits stands at the end of the list
#define FAR_BACK_MS 8000 // Up held this long in the month view gets to the end

enum { READ, MEDITATE, STRETCH, JOURNAL, NO_SOCIAL_MEDIA, WATER }; // slots, and rows

typedef struct {
  const char *name;
  void (*stored)(void);   // puts what an earlier run left; NULL: the sample habits
  void (*scenario)(void); // NULL: the app must not open
  void (*closed)(void);   // looks after it closed; NULL: nothing to see
} Test;

// Days in the month view of December 2026.
#define ON_16TH BY_SHAPE(104, 74), BY_SHAPE(139, 123)
#define ON_11TH BY_SHAPE(155, 126), BY_SHAPE(118, 103)
#define ON_1ST BY_SHAPE(83, 48), BY_SHAPE(97, 83)

// To check later that nothing came of a touch.
typedef struct {
  int frames;
  int writes;
  int buzzes;
} Seen;

#define RUN(scenario) run((Test){#scenario, NULL, scenario, NULL})
#define RUN_WITH(stored, scenario) run((Test){#scenario, stored, scenario, NULL})
#define RUN_CLOSED(scenario, closed) run((Test){#scenario, NULL, scenario, closed})

static void run(Test test);

static void select_saves_then_buzzes(void);
static void clearing_stops_the_buzz(void);
static void second_buzz_is_not_lost(void);
static void moving_lets_the_buzz_go_on(void);
static void quiet_time_is_silent(void);
static void held_down_stops_at_the_end(void);
static void second_slide_starts_from_the_first(void);
static void holding_select_opens_the_month(void);
static void another_habit_under_select(void);
static void another_day_under_select(void);
static void removed_habit_under_select(void);
static void buttons_without_habits(void);

static void tap_selects_and_checks_in(void);
static void quick_taps_each_count(void);
static void taps_beside_the_rows(void);
static void tap_while_the_list_moves(void);
static void finger_held_opens_the_month(void);
static void finger_held_too_short_or_moved(void);
static void second_finger_down_starts_the_hold_again(void);
static void finger_held_in_quiet_time(void);
static void drag_follows_the_finger(void);
static void drag_let_go_between_places(void);
static void quick_drag_goes_one_row_on(void);
static void drag_to_both_ends(void);
static void drag_with_all_in_view(void);
static void drags_change_nothing(void);
static void drag_during_a_move(void);
static void drag_beside_a_month(void);
static void second_tap_in_the_same_place(void);
static void touches_under_the_lowest_bar(void);
static void tap_in_a_scrolled_list(void);
static void up_and_down_in_a_scrolled_list(void);
static void select_out_of_view_goes_back(void);
static void interrupted_drag(void);
static void button_during_a_drag(void);
static void down_during_a_long_drag(void);
static void taps_on_a_notice_in_a_scrolled_list(void);
static void tap_where_a_notice_was(void);
static void roll_goes_on_from_the_finger(void);
static void roll_stops_at_the_end(void);
static void slow_lift_does_not_roll(void);
static void finger_stops_a_roll(void);
static void select_in_a_roll_goes_back(void);
static void up_and_down_in_a_roll(void);
static void interrupted_roll(void);
static void scrolled_list_goes_back(void);
static void swipe_right_is_back(void);
static void other_swipes_do_nothing(void);
static void swipes_change_the_month(void);
static void swipes_while_editing(void);
static void touch_ends_celebration(void);
static void button_ends_a_touch(void);
static void month_buttons_end_a_touch(void);
static void new_day_ends_a_touch(void);
static void message_ends_a_touch(void);
static void restore_ends_a_touch(void);
static void lost_focus_ends_a_touch(void);
static void touches_under_a_notification(void);
static void touch_under_a_held_select(void);
static void touch_after_a_held_select(void);
static void curved_drag_is_no_swipe(void);
static void touches_on_a_notice(void);
static void tap_during_a_restore(void);
static void touches_without_habits(void);
static void touches_that_do_not_count(void);
static void touch_after_leaving(void);

static void tap_places_the_cursor(void);
static void taps_beside_the_days(void);
static void taps_while_a_month_moves(void);
static void hold_while_a_month_moves(void);
static void hold_changes_the_day(void);
static void hold_beside_the_cursor(void);
static void other_touches_change_no_day(void);
static void rest_of_a_hold_does_nothing(void);
static void hold_from_the_list_changes_no_day(void);
static void swipes_after_a_tap(void);
static void buttons_after_a_tap(void);
static void button_ends_a_hold(void);
static void hold_under_a_held_select(void);
static void interrupted_hold(void);
static void month_closes_under_a_hold(void);
static void hold_not_saved(void);
static void hold_in_quiet_time(void);
static void tap_on_a_day_too_old(void);
static void tap_before_the_window(void);

static void failed_write_is_told(void);
static void notice_starts_again(void);
static void no_new_day_before_the_old_one_is_stored(void);
static void another_habit_is_saved(void);
static void another_habit_is_saved_in_its_month(void);
static void another_habit_is_saved_on_a_new_day(void);
static void added_in_2028(void);
static void today_is_before_the_window(void);
static void done_since_august_2025(void);
static void too_old_to_change(void);

static void dots_celebrate(void);
static void select_down_ends_celebration(void);
static void down_ends_celebration(void);
static void down_at_the_end_ends_celebration(void);
static void back_ends_celebration(void);
static void no_celebration_when_not_saved(void);
static void dots_celebrate_beside_an_unsaved_habit(void);
static void message_ends_celebration(void);
static void new_day_ends_celebration(void);
static void no_celebration_in_the_month(void);
static void no_celebration_without_a_header(void);

static void months_slide(void);
static void editing_steps_days(void);
static void held_up_steps_days(void);
static void held_up_goes_on_after_a_level(void);
static void held_up_steps_months(void);
static void read_since_september_2025(void);
static void back_from_a_cleared_first_day(void);

static void new_day_in_the_list(void);
static void new_day_while_editing(void);
static void clock_set_back(void);
static void new_week_in_the_list(void);
static void new_week_during_a_move(void);
static void clock_set_back_in_this_week(void);
static void month_opens_from_this_week(void);

static void message_with_the_month_open(void);
static void week_start_with_the_month_open(void);
static void other_week_starts_change_nothing(void);
static void week_start_not_saved(void);
static void this_week_in_the_list(void);
static void other_list_days_change_nothing(void);
static void list_days_not_saved(void);
static void this_week_after_a_restart(void);
static void choose_this_week(void);
static void no_header_and_back(void);
static void month_from_a_high_row(void);
static void message_numbers(void);
static void done_day_stays_full(void);
static void ignored_messages(void);
static void message_not_saved(void);
static void header_not_saved(void);
static void message_while_a_habit_waits(void);
static void another_habit_is_saved_while_a_removal_waits(void);
static void largest_message(void);

static void backup_read_during_a_celebration(void);
static void backup_answer_fits(void);
static void backup_answer_too_large(void);
static void backup_read_with_a_busy_outbox(void);
static void restored_from_an_open_month(void);
static void restored_from_the_month_of_a_kept_slot(void);
static void restored_during_a_celebration(void);
static void restore_not_saved(void);
static void restored_with_a_damaged_habit(void);
static void restored_but_not_loaded(void);
static void restored_and_closed(void);
static void menu_has_the_backups_count(void);
static void restore_given_up(void);
static void restore_goes_quiet(void);
static void restore_that_ends_leaves_no_timer(void);
static void restore_goes_quiet_in_a_month(void);

static void nothing_stored(void);
static void first_start(void);
static void unwritable_header(void);
static void first_start_without_header(void);
static void first_habit(void);
static void last_habit_removed(void);
static void last_habit_is_gone(void);
static void after_the_last_habit(void);
static void empty_after_a_restart(void);
static void only_an_unreadable_habit(void);
static void nothing_but_unreadable(void);
static void habit_missed_at_the_start(void);
static void one_damaged_record(void);
static void one_unreadable_habit(void);
static void two_damaged_records(void);
static void two_unreadable_habits(void);
static void unreadable_storage(void);
static void error_screen_only(void);
static void smaller_error_screen(void);
static void regular_error_screen(void);
static void larger_error_screen(void);
static void text_size_smallest(void);
static void text_size_smaller(void);
static void text_size_larger(void);
static void unreadable_and_smaller(void);
static void unreadable_and_larger(void);
static void sizes_are_smaller(void);
static void sizes_are_regular(void);
static void sizes_are_larger(void);
static void text_size_changes_while_open(void);
static void smaller_text_chosen(void);
static void smaller_text_chosen_before(void);
static void larger_text_chosen_in_the_month(void);
static void larger_text_restarted_at_smaller(void);
static void smaller_text_on_a_larger_watch(void);
static void other_text_sizes_change_nothing(void);
static void text_size_not_saved(void);
static void restored_text_size(void);
static void unreadable_with_a_choice(void);
static void select_and_close(void);
static void menu_has_the_count(void);
static void select_unsaved_and_close(void);
static void menu_has_no_text(void);

static int32_t december(int day);
static int stored_level(int slot, int32_t day);
static int stored_week_start(void);
static int stored_list_days(void);
static int stored_text_size(void);
static void send_week_start(int week_start);
static void send_list_days(int list_days);
static void send_text_size(int choice);
static void check_strip(int today_column, const char *sizes);
static void store_habit(int slot, const Habit *habit);
static void press_times(ButtonId button, int times);
static int row_y(int row);
static void tap_row(int row);
static void hold_at(int x, int y, uint32_t ms);
static void swipe(int across, int up_down, uint32_t ms);
static Seen seen_now(void);
static void check_nothing_since(Seen seen);
static void check_nothing_saved_since(Seen seen);
static void check_ends_touch(int (*interrupt)(void));
static void ten_habits(void);
static int first_top(void);
static void flick(int speed);
static void scroll_to_end(void);
static void check_scrolled(int row);
static void check_list_rests_on(int row);
static int restore_again(void);
static int notification(void);
static int next_day(void);
static int rename_water(void);
static void go_to_month(void);
static void fill_all_but_journal(void);
static void send_name(int slot, const char *name);
static void ask_backup(int32_t at);
static void send_import(int step, int32_t at, const void *data, int size);
static void restore_two(void);
static int32_t sent_number(uint32_t key);
static void send_header(int32_t header);
static void select_unsaved_read(void);
static void check_saved(const char *buzz);
static void check_not_saved(const char *notice, int buzzes);

static int32_t s_import_run = 5000; // the watch ignores one that it has done

int main(void) {
  RUN(select_saves_then_buzzes);
  RUN(clearing_stops_the_buzz);
  RUN(second_buzz_is_not_lost);
  RUN(moving_lets_the_buzz_go_on);
  RUN(quiet_time_is_silent);
  RUN(held_down_stops_at_the_end);
  RUN(second_slide_starts_from_the_first);
  RUN(holding_select_opens_the_month);
  RUN(another_habit_under_select);
  RUN(another_day_under_select);
  RUN(removed_habit_under_select);
  run((Test){"buttons_without_habits", nothing_stored, buttons_without_habits, menu_has_no_text});

  RUN(tap_selects_and_checks_in);
  RUN(quick_taps_each_count);
  RUN(taps_beside_the_rows);
  RUN(tap_while_the_list_moves);
  RUN(finger_held_opens_the_month);
  RUN(finger_held_too_short_or_moved);
  RUN(second_finger_down_starts_the_hold_again);
  RUN(finger_held_in_quiet_time);
  RUN(drag_follows_the_finger);
  RUN(drag_let_go_between_places);
  RUN(quick_drag_goes_one_row_on);
  RUN(drag_to_both_ends);
  RUN(drag_with_all_in_view);
  RUN(drags_change_nothing);
  RUN(drag_during_a_move);
  RUN(drag_beside_a_month);
  RUN(second_tap_in_the_same_place);
  // On the Time 2 no row reaches below its bar, and all six fit without a header: layout_host.c has that.
  if (!IS_RECT) RUN(touches_under_the_lowest_bar);
  RUN(tap_in_a_scrolled_list);
  RUN(up_and_down_in_a_scrolled_list);
  RUN(select_out_of_view_goes_back);
  RUN(interrupted_drag);
  RUN(button_during_a_drag);
  RUN(down_during_a_long_drag);
  RUN(taps_on_a_notice_in_a_scrolled_list);
  RUN(tap_where_a_notice_was);
  RUN(roll_goes_on_from_the_finger);
  RUN(roll_stops_at_the_end);
  RUN(slow_lift_does_not_roll);
  RUN(finger_stops_a_roll);
  RUN(select_in_a_roll_goes_back);
  RUN(up_and_down_in_a_roll);
  RUN(interrupted_roll);
  RUN(scrolled_list_goes_back);
  RUN(swipe_right_is_back);
  RUN(other_swipes_do_nothing);
  RUN(swipes_change_the_month);
  RUN(swipes_while_editing);
  RUN(touch_ends_celebration);
  RUN(button_ends_a_touch);
  RUN(month_buttons_end_a_touch);
  RUN(new_day_ends_a_touch);
  RUN(message_ends_a_touch);
  RUN(restore_ends_a_touch);
  RUN(lost_focus_ends_a_touch);
  RUN(touches_under_a_notification);
  RUN(touch_under_a_held_select);
  RUN(touch_after_a_held_select);
  RUN(curved_drag_is_no_swipe);
  RUN(touches_on_a_notice);
  RUN(tap_during_a_restore);
  run((Test){"touches_without_habits", nothing_stored, touches_without_habits, menu_has_no_text});
  RUN(touches_that_do_not_count);
  RUN(touch_after_leaving);

  RUN(tap_places_the_cursor);
  RUN(taps_beside_the_days);
  RUN(taps_while_a_month_moves);
  RUN(hold_while_a_month_moves);
  RUN(hold_changes_the_day);
  RUN(hold_beside_the_cursor);
  RUN(other_touches_change_no_day);
  RUN(rest_of_a_hold_does_nothing);
  RUN(hold_from_the_list_changes_no_day);
  RUN(swipes_after_a_tap);
  RUN(buttons_after_a_tap);
  RUN(button_ends_a_hold);
  RUN(hold_under_a_held_select);
  RUN(interrupted_hold);
  RUN(month_closes_under_a_hold);
  RUN(hold_not_saved);
  RUN(hold_in_quiet_time);
  RUN_WITH(done_since_august_2025, tap_on_a_day_too_old);
  RUN_WITH(added_in_2028, tap_before_the_window);

  RUN(failed_write_is_told);
  RUN(notice_starts_again);
  RUN(no_new_day_before_the_old_one_is_stored);
  RUN_CLOSED(another_habit_is_saved, menu_has_no_text);
  RUN(another_habit_is_saved_in_its_month);
  RUN(another_habit_is_saved_on_a_new_day);
  RUN_WITH(added_in_2028, today_is_before_the_window);
  RUN_WITH(done_since_august_2025, too_old_to_change);

  RUN(dots_celebrate);
  RUN(select_down_ends_celebration);
  RUN(down_ends_celebration);
  RUN(down_at_the_end_ends_celebration);
  RUN(back_ends_celebration);
  RUN(no_celebration_when_not_saved);
  RUN_CLOSED(dots_celebrate_beside_an_unsaved_habit, menu_has_no_text);
  RUN(message_ends_celebration);
  RUN(new_day_ends_celebration);
  RUN(no_celebration_in_the_month);
  RUN(no_celebration_without_a_header);

  RUN(months_slide);
  RUN(editing_steps_days);
  RUN(held_up_steps_days);
  RUN(held_up_goes_on_after_a_level);
  RUN(held_up_steps_months);
  RUN_WITH(read_since_september_2025, back_from_a_cleared_first_day);

  RUN(new_day_in_the_list);
  RUN(new_day_while_editing);
  RUN(clock_set_back);
  RUN(new_week_in_the_list);
  RUN(new_week_during_a_move);
  RUN(clock_set_back_in_this_week);
  RUN(month_opens_from_this_week);

  RUN(message_with_the_month_open);
  RUN(week_start_with_the_month_open);
  RUN(other_week_starts_change_nothing);
  RUN(week_start_not_saved);
  RUN(this_week_in_the_list);
  RUN(other_list_days_change_nothing);
  RUN(list_days_not_saved);
  RUN_WITH(choose_this_week, this_week_after_a_restart);
  RUN(no_header_and_back);
  RUN(month_from_a_high_row);
  RUN(message_numbers);
  RUN(done_day_stays_full);
  RUN(ignored_messages);
  RUN(message_not_saved);
  RUN(header_not_saved);
  RUN_CLOSED(message_while_a_habit_waits, menu_has_no_text);
  RUN_CLOSED(another_habit_is_saved_while_a_removal_waits, menu_has_no_text);
  RUN(largest_message);

  RUN(backup_read_during_a_celebration);
  RUN(backup_answer_fits);
  RUN(backup_answer_too_large);
  RUN(backup_read_with_a_busy_outbox);
  RUN(restored_from_an_open_month);
  RUN(restored_from_the_month_of_a_kept_slot);
  RUN(restored_during_a_celebration);
  RUN(restore_not_saved);
  RUN(restored_with_a_damaged_habit);
  RUN(restored_but_not_loaded);
  RUN_CLOSED(restored_and_closed, menu_has_the_backups_count);
  RUN(restore_given_up);
  RUN(restore_goes_quiet);
  RUN(restore_that_ends_leaves_no_timer);
  RUN(restore_goes_quiet_in_a_month);

  RUN_WITH(nothing_stored, first_start);
  run((Test){"first_start_without_header", unwritable_header, first_start_without_header,
             menu_has_no_text});
  RUN_WITH(nothing_stored, first_habit);
  run((Test){"last_habit_removed", done_since_august_2025, last_habit_removed, last_habit_is_gone});
  RUN_WITH(after_the_last_habit, empty_after_a_restart);
  RUN_WITH(only_an_unreadable_habit, nothing_but_unreadable);
  run((Test){"habit_missed_at_the_start", habit_missed_at_the_start, NULL, error_screen_only});
  RUN_WITH(one_damaged_record, one_unreadable_habit);
  RUN_WITH(two_damaged_records, two_unreadable_habits);
  run((Test){"unreadable_storage", unreadable_storage, NULL, error_screen_only});
  run((Test){"smaller_error_screen", unreadable_and_smaller, NULL, smaller_error_screen});
  // The choice can't be read either.
  run((Test){"regular_error_screen", unreadable_with_a_choice, NULL, regular_error_screen});
  run((Test){"larger_error_screen", unreadable_and_larger, NULL, larger_error_screen});
  RUN(sizes_are_regular);
  RUN_WITH(text_size_smallest, sizes_are_smaller);
  RUN_WITH(text_size_smaller, sizes_are_smaller);
  RUN_WITH(text_size_larger, sizes_are_larger);
  RUN(text_size_changes_while_open);
  RUN(smaller_text_chosen);
  RUN_WITH(smaller_text_chosen_before, sizes_are_smaller);
  RUN(larger_text_chosen_in_the_month);
  RUN_WITH(larger_text_restarted_at_smaller, sizes_are_larger);
  RUN_WITH(text_size_larger, smaller_text_on_a_larger_watch);
  RUN(other_text_sizes_change_nothing);
  RUN(text_size_not_saved);
  RUN_WITH(text_size_smaller, restored_text_size);
  RUN_CLOSED(select_and_close, menu_has_the_count);
  RUN_CLOSED(select_unsaved_and_close, menu_has_no_text);
  return checks_done("main, " SHAPE_NAME);
}

// Each in a process of its own, where the app's variables start fresh.
static void run(Test test) {
  fflush(stdout);
  pid_t child = fork();
  if (child == 0) {
    checks_failed = 0;
    empty_storage();
    set_clock(december(18), 12, 0, 0);
    if (test.stored) {
      test.stored();
    } else {
      put_samples(december(18));
    }
    app_scenario = test.scenario;
    app_main();
    CHECK(app_opened == (test.scenario != NULL));
    if (test.closed) test.closed();
    fflush(stdout);
    _exit(checks_failed ? 1 : 0);
  }
  int status = 1;
  if (child > 0) waitpid(child, &status, 0);
  if (status == 0) return;
  printf("  in %s\n", test.name);
  checks_failed++;
}

// The list.

static void select_saves_then_buzzes(void) {
  int writes = s_writes;
  press(SELECT);
  CHECK_INT(stored_level(READ, december(18)), 2);
  CHECK_INT(s_writes, writes + 1);
  CHECK_INT(shown.overview.habits[READ].level, 2);
  CHECK_INT(buzzed.started, 1);
  CHECK_STR(buzzed.pattern, "180");
  CHECK_INT(buzzed.writes, writes + 1);
  CHECK_STR(shown.notice, "");
}

static void clearing_stops_the_buzz(void) {
  press(SELECT);
  CHECK(buzzed.running);
  press(SELECT);
  CHECK_INT(stored_level(READ, december(18)), 0);
  CHECK(!buzzed.running);
  CHECK_INT(buzzed.started, 1);
}

static void second_buzz_is_not_lost(void) {
  press(DOWN);
  press(SELECT);
  CHECK_INT(stored_level(MEDITATE, december(18)), 1);
  CHECK_STR(buzzed.pattern, "60");
  press(SELECT);
  CHECK_INT(stored_level(MEDITATE, december(18)), 2);
  CHECK_INT(buzzed.started, 2);
  CHECK_STR(buzzed.pattern, "180");
}

static void moving_lets_the_buzz_go_on(void) {
  press(SELECT);
  press(DOWN);
  wait_ms(130); // 170 of its 180 ms
  CHECK_INT(shown.row, MEDITATE);
  CHECK(buzzed.running);
  wait_ms(20);
  CHECK(!buzzed.running);
  CHECK_INT(buzzed.started, 1);
}

static void quiet_time_is_silent(void) {
  quiet_time = true;
  press(SELECT);
  CHECK_INT(stored_level(READ, december(18)), 2);
  CHECK_INT(buzzed.started, 0);
}

static void held_down_stops_at_the_end(void) {
  int frames = shown.frames;
  press(UP);
  CHECK_INT(shown.row, READ);
  CHECK_INT(shown.frames, frames);

  hold(DOWN, 549); // steps at 0, 400 and 550 ms
  wait_ms(300);
  CHECK_INT(shown.row, STRETCH);
  press_times(UP, 2);
  hold(DOWN, 550);
  wait_ms(300);
  CHECK_INT(shown.row, JOURNAL);
  hold(DOWN, 2000);
  wait_ms(300);
  CHECK_INT(shown.row, WATER);
}

static void second_slide_starts_from_the_first(void) {
  press(DOWN);
  wait_ms(1000);
  CHECK_INT(shown.row, MEDITATE);
  int top = shown.list.rows[MEDITATE].top;
  press(UP);
  wait_ms(1000);
  CHECK(shown.list.rows[MEDITATE].top != top);

  press(DOWN);
  button_down(DOWN);
  CHECK_INT(shown.row, MEDITATE);
  CHECK_INT(shown.list.rows[MEDITATE].top, top);
  wait_ms(40);
  button_up(DOWN);
  wait_ms(200); // 240 of its 250 ms
  int frames = shown.frames;
  wait_ms(50);
  CHECK(shown.frames > frames);
  CHECK_INT(shown.row, STRETCH);
  frames = shown.frames;
  wait_ms(1000);
  CHECK_INT(shown.frames, frames);
}

static void holding_select_opens_the_month(void) {
  hold(SELECT, 499);
  CHECK_INT(stored_level(READ, december(18)), 2);
  wait_ms(1000);
  CHECK_INT(shown.view, LIST);

  int writes = s_writes;
  hold(SELECT, 501);
  CHECK_INT(shown.view, OPENING);
  CHECK_INT(shown.progress, 0);
  wait_ms(300); // of 320
  CHECK_INT(shown.view, OPENING);
  CHECK(shown.progress > PROGRESS_ONE / 2);
  wait_ms(60);
  CHECK_INT(shown.view, MONTH);
  CHECK_STR(shown.month.title, "December");
  CHECK_INT(shown.month.edited, NO_DAY);
  CHECK_INT(s_writes, writes);
}

static void another_habit_under_select(void) {
  int writes = s_writes;
  button_down(SELECT);
  press(DOWN);
  button_up(SELECT);
  CHECK_INT(s_writes, writes);
  wait_ms(1000);
  CHECK_INT(shown.row, MEDITATE);
}

static void another_day_under_select(void) {
  set_clock(december(19), 3, 59, 59);
  wait_ms(900);
  int writes = s_writes;
  button_down(SELECT);
  wait_ms(200);
  CHECK_STR(shown.overview.today, "2026-12-19");
  button_up(SELECT);
  CHECK_INT(s_writes, writes);
  press(SELECT);
  CHECK_INT(stored_level(READ, december(19)), 1);
  CHECK_INT(stored_level(READ, december(18)), 1);
}

static void removed_habit_under_select(void) {
  button_down(SELECT);
  send_name(READ, "");
  button_up(SELECT);
  CHECK_STR(shown.overview.habits[shown.row].name, "Meditate");
  CHECK_INT(stored_level(MEDITATE, december(18)), 0);

  button_down(SELECT);
  send_name(MEDITATE, "");
  wait_ms(600);
  CHECK_INT(shown.view, LIST);
  CHECK_STR(shown.overview.habits[shown.row].name, "Stretch");
  button_up(SELECT);
  CHECK_INT(stored_level(STRETCH, december(18)), 0);
}

// Not saved, or refused.

static void buttons_without_habits(void) {
  CHECK_INT(shown.overview.count, 0);
  int writes = s_writes;
  const ButtonId buttons[] = {SELECT, UP, DOWN};
  for (int i = 0; i < 3; i++) {
    press(buttons[i]);
    hold(buttons[i], 1000);
    wait_ms(1000);
    CHECK_INT(shown.view, LIST);
  }
  CHECK_INT(s_writes, writes);
  CHECK_INT(buzzed.started, 0);
  CHECK_STR(shown.notice, "");
  press(BACK);
  CHECK(!app_open);
}

// Touch in the list. At the start Read is at 46 to 118, Meditate at 122 to 154, Stretch at 158 to
// 190; on the Time 2 at 30 to 96, 98 to 126 and 128 to 156.

static void tap_selects_and_checks_in(void) {
  int writes = s_writes;
  tap_row(MEDITATE);
  wait_ms(1000);
  CHECK_INT(shown.row, MEDITATE);
  CHECK_INT(s_writes, writes);
  CHECK_INT(buzzed.started, 0);

  tap_row(READ);
  wait_ms(1000);
  CHECK_INT(shown.row, READ);
  CHECK_INT(s_writes, writes);
  tap(130, 80);
  CHECK_INT(s_writes, writes + 1);
  CHECK_INT(stored_level(READ, december(18)), 2);
  CHECK_INT(buzzed.started, 1);
  check_saved("180");
}

static void quick_taps_each_count(void) {
  tap(130, 80);
  wait_ms(50);
  tap(130, 80);
  CHECK_INT(stored_level(READ, december(18)), 0);
  CHECK(!buzzed.running);
  tap(130, 80);
  CHECK_INT(stored_level(READ, december(18)), 1);
  check_saved("60");
}

static void taps_beside_the_rows(void) {
  static const int PLACES[][2] = {
      {BY_SHAPE(130, 100), BY_SHAPE(120, 97)},
      {BY_SHAPE(130, 100), BY_SHAPE(30, 20)},
      {BY_SHAPE(20, 3), 60},
      {BY_SHAPE(130, 100), BY_SHAPE(235, 221)},
  };
  int writes = s_writes, frames = shown.frames;
  for (int i = 0; i < 4; i++) {
    tap(PLACES[i][0], PLACES[i][1]);
    wait_ms(1000);
    touch_down(PLACES[i][0], PLACES[i][1]);
    wait_ms(1000);
    touch_up();
  }
  CHECK_INT(s_writes, writes);
  CHECK_INT(shown.frames, frames);
  CHECK_INT(buzzed.started, 0);
}

static void tap_while_the_list_moves(void) {
  int writes = s_writes, y = row_y(MEDITATE);
  tap(130, y);
  wait_ms(100);
  tap(130, y);
  wait_ms(1000);
  CHECK_INT(shown.row, MEDITATE);
  CHECK_INT(s_writes, writes);
  // Nor does a finger that came down then open a month.
  press(DOWN);
  touch_down(130, y);
  wait_ms(1000);
  touch_up();
  CHECK_INT(shown.view, LIST);
}

static void finger_held_opens_the_month(void) {
  int writes = s_writes;
  touch_down(130, row_y(STRETCH));
  wait_ms(499);
  CHECK_INT(shown.view, LIST);
  CHECK_INT(shown.row, READ);
  wait_ms(2);
  CHECK_INT(shown.view, OPENING);
  CHECK_INT(shown.row, STRETCH);
  CHECK(shown.list.rows[STRETCH].filled);
  CHECK_INT(buzzed.started, 1);
  CHECK_STR(buzzed.pattern, "40");
  wait_ms(400);
  CHECK_INT(shown.view, MONTH);
  CHECK_STR(shown.month.title, "December");
  touch_move(130, 60);
  touch_up();
  wait_ms(1000);
  CHECK_INT(shown.view, MONTH);
  CHECK_STR(shown.month.title, "December");
  CHECK_INT(shown.month.edited, NO_DAY);
  press(BACK);
  wait_ms(1000);
  CHECK_INT(shown.view, LIST);
  CHECK_INT(shown.row, STRETCH);
  CHECK_INT(s_writes, writes);
  CHECK_INT(buzzed.started, 1);
}

static void finger_held_too_short_or_moved(void) {
  int writes = s_writes, frames = shown.frames;
  for (int row = READ; row <= MEDITATE; row++) {
    touch_down(130, row_y(row));
    wait_ms(400);
    touch_up();
    wait_ms(1000);

    touch_down(130, row_y(row));
    wait_ms(300);
    touch_move(141, row_y(row));
    wait_ms(1000);
    touch_move(130, row_y(row));
    touch_up();
    wait_ms(1000);
  }
  CHECK_INT(shown.frames, frames);
  CHECK_INT(s_writes, writes);
  CHECK_INT(buzzed.started, 0);
}

// The lift between them never came.
static void second_finger_down_starts_the_hold_again(void) {
  touch_down(CENTER_X, row_y(MEDITATE));
  wait_ms(300);
  touch_down(CENTER_X, row_y(MEDITATE));
  wait_ms(400);
  CHECK_INT(shown.view, LIST);
  wait_ms(600);
  CHECK_INT(shown.view, MONTH);
  CHECK_INT(shown.row, MEDITATE);
  touch_up();
}

static void finger_held_in_quiet_time(void) {
  quiet_time = true;
  touch_down(130, row_y(STRETCH));
  wait_ms(1000);
  touch_up();
  CHECK_INT(shown.view, MONTH);
  CHECK_INT(buzzed.started, 0);
}

// The six habits, from the opening screen: SCROLL_PX on, the last five are whole in view, and that is the end.
static void drag_follows_the_finger(void) {
  int frames = shown.frames;
  touch_down(130, 200);
  touch_move(130, 190);
  CHECK_INT(shown.frames, frames);
  for (int px = 1; px <= SCROLL_PX; px++) {
    touch_move(130, 190 - px);
    CHECK_INT(shown.row, READ);
    CHECK_INT(shown.list.rows[MEDITATE].top, BY_SHAPE(122, 98) - px);
    CHECK_INT(shown.list.rows[JOURNAL].top, BY_SHAPE(194, 158) - px);
    if (px < 70) {
      const RowFrame *read = &shown.list.rows[READ];
      CHECK_INT(read->bottom - read->top, shown.metrics->selected_height);
    }
  }
  check_scrolled(READ);
  CHECK_INT(shown.list.hidden_above, READ);
  CHECK_INT(shown.list.hidden_below, NO_ROW);
  frames = shown.frames;
  wait_ms(2000); // still down, longer than a long press
  CHECK_INT(shown.frames, frames);
  CHECK_INT(shown.view, LIST);
  touch_move(130, 200);
  check_list_rests_on(READ);
  touch_up();
  wait_ms(1000);
  check_list_rests_on(READ);
}

static void drag_let_go_between_places(void) {
  static const int ENDS[] = {190 - (SCROLL_PX / 2 - 1), 190 - SCROLL_PX / 2}; // before halfway, and halfway
  for (int i = 0; i < 2; i++) {
    touch_down(130, 200);
    wait_ms(400);
    touch_move(130, ENDS[i]);
    touch_up();
    int frames = shown.frames;
    wait_ms(60);
    CHECK(shown.frames > frames);
    wait_ms(90); // its 125 ms, and a frame
    if (i == 0) check_list_rests_on(READ);
    if (i == 1) check_scrolled(READ);
    frames = shown.frames;
    wait_ms(1000);
    CHECK_INT(shown.frames, frames);
  }
}

static void quick_drag_goes_one_row_on(void) {
  swipe(0, -30, 400); // not halfway
  wait_ms(1000);
  check_list_rests_on(READ);
  swipe(0, -30, 200);
  wait_ms(1000);
  check_scrolled(READ);
  swipe(0, 30, 400);
  wait_ms(1000);
  check_scrolled(READ);
  swipe(0, 30, 200);
  wait_ms(1000);
  check_list_rests_on(READ);
  swipe(0, 30, 200);
  wait_ms(1000);
  check_list_rests_on(READ);

  // Fast at first, but then the finger lies still, also for just over a second.
  touch_down(130, 130);
  wait_ms(100);
  touch_move(130, 100);
  wait_ms(1150);
  touch_up();
  wait_ms(1000);
  check_list_rests_on(READ);
}

// Selected, Water stands right at the end: a drag up changes nothing, and one down and back returns there.
static void drag_to_both_ends(void) {
  scroll_to_end();
  check_scrolled(READ);
  swipe(0, -400, 500);
  wait_ms(1000);
  check_scrolled(READ);
  swipe(0, 400, 500);
  wait_ms(1000);
  check_list_rests_on(READ);

  press_times(DOWN, WATER);
  wait_ms(1000);
  swipe(0, -100, 200);
  wait_ms(1000);
  check_list_rests_on(WATER);
  swipe(0, 400, 500);
  wait_ms(1000);
  CHECK_INT(shown.row, WATER);
  CHECK_INT(shown.list.rows[READ].top, BY_SHAPE(46, 30));
  CHECK(!shown.list.rows[WATER].shown);
  swipe(0, -400, 500);
  wait_ms(1000);
  CHECK_INT(shown.list.rows[WATER].top, BY_SHAPE(154, 150));
  CHECK_INT(shown.list.rows[WATER].bottom, BY_SHAPE(226, 216));
}

static void drag_with_all_in_view(void) {
  for (int slot = WATER; slot > READ; slot--) {
    send_name(slot, "");
    if (slot > JOURNAL) continue;
    int frames = shown.frames;
    swipe(0, -100, 100);
    swipe(0, 100, 500);
    wait_ms(1000);
    CHECK_INT(shown.frames, frames);
    check_list_rests_on(READ);
  }
}

// Whichever habit is selected; nor do they select another one.
static void drags_change_nothing(void) {
  for (int header = 0; header < HEADER_VALUES; header++) {
    for (int size = TEXT_SMALLER; size <= TEXT_LARGER; size++) {
      send_header(header);
      send_text_size(size);
      int writes = s_writes;
      press_times(UP, SLOTS);
      press_times(DOWN, size);
      wait_ms(500);
      int row = shown.row;
      for (int distance = -240; distance <= 240; distance += 24) {
        if (distance == 0) continue; // a tap, or a long press
        for (int ms = 100; ms <= 900; ms += 400) {
          swipe(0, distance, (uint32_t)ms);
          wait_ms(200);
          CHECK_INT(shown.view, LIST);
        }
      }
      CHECK_INT(s_writes, writes);
      press(SELECT); // back to it, or a step when it is in view
      wait_ms(500);
      CHECK_INT(shown.row, row);
    }
  }
}

static void drag_during_a_move(void) {
  press(DOWN);
  wait_ms(50);
  touch_down(130, 200);
  touch_move(130, 100);
  CHECK_INT(shown.row, MEDITATE);
  CHECK_INT(shown.list.rows[STRETCH].top, BY_SHAPE(158 - 90, 128 - 30)); // the Time 2's list ends there
  touch_up();
  // And while the last one settles.
  swipe(0, 30, 100);
  touch_down(130, 100);
  touch_move(130, 200);
  touch_up();
  wait_ms(1000);
  check_list_rests_on(MEDITATE);
}

// The month closes to the selected habit in its own place.
static void drag_beside_a_month(void) {
  press_times(DOWN, STRETCH);
  wait_ms(1000);
  swipe(0, -100, 500);
  wait_ms(1000);
  CHECK_INT(shown.list.rows[STRETCH].top, BY_SHAPE(46, 60));
  go_to_month();
  CHECK_INT(shown.row, STRETCH);
  press(BACK);
  wait_ms(1000);
  check_list_rests_on(STRETCH);

  // Another one's, by touch.
  scroll_to_end();
  touch_down(CENTER_X, row_y(WATER));
  wait_ms(1000);
  touch_up();
  CHECK_INT(shown.view, MONTH);
  CHECK_INT(shown.row, WATER);
  press(BACK);
  wait_ms(1000);
  check_list_rests_on(WATER);
}

// The habit under the finger grows where it is, so a second tap there checks it in.
static void second_tap_in_the_same_place(void) {
  const int lowest = BY_SHAPE(JOURNAL, NO_SOCIAL_MEDIA);
  int writes = s_writes;
  tap(CENTER_X, 210);
  wait_ms(1000);
  CHECK_INT(shown.row, lowest);
  CHECK_INT(shown.list.rows[lowest].top, BY_SHAPE(154, 150));
  CHECK_INT(shown.list.rows[lowest].bottom, BY_SHAPE(226, 216));
  CHECK_INT(s_writes, writes);
  tap(CENTER_X, 210);
  wait_ms(1000);
  CHECK_INT(shown.row, lowest);
  CHECK_INT(s_writes, writes + 1);
  CHECK_INT(shown.list.rows[lowest].top, BY_SHAPE(154, 150));

  // A button goes to the next habit's own place, as after another button.
  press(UP);
  wait_ms(1000);
  check_list_rests_on(lowest - 1);
  tap(CENTER_X, 210);
  wait_ms(1000);
  CHECK_INT(shown.row, lowest);
  press(DOWN);
  wait_ms(1000);
  check_list_rests_on(lowest + 1);
}

// Without a header the fifth row is at 206 to 238, and its bar ends at 212: the rest of the row still
// belongs to it.
static void touches_under_the_lowest_bar(void) {
  send_header(HEADER_NONE);
  wait_ms(1000);
  int writes = s_writes;
  tap(CENTER_X, 237);
  wait_ms(1000);
  CHECK_INT(shown.row, NO_SOCIAL_MEDIA);
  CHECK_INT(shown.list.rows[NO_SOCIAL_MEDIA].bottom, 212);
  CHECK_INT(s_writes, writes);
  tap(CENTER_X, 237);
  wait_ms(1000);
  CHECK_INT(shown.row, NO_SOCIAL_MEDIA);
  CHECK_INT(s_writes, writes + 1);
  tap(CENTER_X, 238);
  tap(40, 237); // outside the circle
  wait_ms(1000);
  CHECK_INT(s_writes, writes + 1);

  touch_down(CENTER_X, 237);
  wait_ms(1000);
  touch_up();
  CHECK_INT(shown.view, MONTH);
  CHECK_INT(shown.row, NO_SOCIAL_MEDIA);
  press(BACK);
  wait_ms(1000);

  // A notice there still wins.
  press_times(UP, SLOTS);
  wait_ms(1000);
  tap(CENTER_X, 237);
  wait_ms(1000);
  CHECK_INT(shown.list.rows[NO_SOCIAL_MEDIA].bottom, 212);
  s_failing_write = KEY_HABITS + NO_SOCIAL_MEDIA;
  press(SELECT);
  CHECK_STR(shown.notice, "Not saved");
  s_failing_write = 0;
  int level = shown.overview.habits[NO_SOCIAL_MEDIA].level;
  tap(CENTER_X, 237);
  wait_ms(500);
  CHECK_INT(shown.row, NO_SOCIAL_MEDIA);
  CHECK_INT(shown.overview.habits[NO_SOCIAL_MEDIA].level, level);
}

static void tap_in_a_scrolled_list(void) {
  scroll_to_end();
  int writes = s_writes;
  CHECK_INT(row_y(STRETCH), BY_SHAPE(98, 74));
  for (int level = 0; level <= 2; level++) {
    tap(CENTER_X, BY_SHAPE(98, 74)); // where Read was
    wait_ms(1000);
    CHECK_INT(shown.row, STRETCH);
    CHECK_INT(shown.list.rows[MEDITATE].top, BY_SHAPE(46, 30));
    CHECK_INT(shown.list.rows[STRETCH].top, BY_SHAPE(82, 60));
    CHECK_INT(stored_level(STRETCH, december(18)), level);
    CHECK_INT(s_writes, writes + level);
  }
  // The selected one stays where it is, for Select too. On the Time 2 the list is already at its end.
  swipe(0, -30, 200);
  wait_ms(1000);
  CHECK_INT(shown.list.rows[STRETCH].top, BY_SHAPE(46, 60));
  press(SELECT);
  wait_ms(1000);
  CHECK_INT(stored_level(STRETCH, december(18)), 0);
  CHECK_INT(shown.list.rows[STRETCH].top, BY_SHAPE(46, 60));
}

static void up_and_down_in_a_scrolled_list(void) {
  // In view: from the selected habit.
  press_times(DOWN, STRETCH);
  scroll_to_end();
  press(DOWN);
  wait_ms(1000);
  check_list_rests_on(JOURNAL);

  // Out of view: from the one in the middle, Journal.
  press_times(UP, JOURNAL);
  wait_ms(1000);
  scroll_to_end();
  press(DOWN);
  wait_ms(1000);
  check_list_rests_on(NO_SOCIAL_MEDIA);
  press_times(UP, NO_SOCIAL_MEDIA);
  wait_ms(1000);
  scroll_to_end();
  press(UP);
  wait_ms(1000);
  check_list_rests_on(STRETCH);
}

// Nobody saw which habit it would have changed.
static void select_out_of_view_goes_back(void) {
  int writes = s_writes;
  for (int held = 0; held < 2; held++) {
    scroll_to_end();
    check_scrolled(READ);
    button_down(SELECT);
    wait_ms(held ? 2000 : 60);
    button_up(SELECT);
    wait_ms(1000);
    check_list_rests_on(READ);
    CHECK_INT(s_writes, writes);
    CHECK_INT(buzzed.started, 0);
  }
  press(SELECT);
  CHECK_INT(s_writes, writes + 1);
  CHECK_INT(stored_level(READ, december(18)), 2);

  // Also when something else has moved the list by the time it comes up.
  int (*const interrupts[])(void) = {rename_water, next_day, notification};
  for (int i = 0; i < 3; i++) {
    for (int held = 0; held < 2; held++) {
      wait_ms(1000);
      scroll_to_end();
      button_down(SELECT);
      interrupts[i]();
      writes = s_writes;
      wait_ms(held ? 700 : 50);
      button_up(SELECT);
      wait_ms(1000);
      check_list_rests_on(READ);
      CHECK_INT(s_writes, writes);
    }
  }
  // A quick second press counts, as the list is on its way back.
  scroll_to_end();
  press(SELECT);
  press(SELECT);
  CHECK_INT(s_writes, writes + 1);
  // And during a drag it is judged by where the list then goes.
  wait_ms(1000);
  touch_down(130, 200);
  touch_move(130, 150);
  press(SELECT);
  touch_move(130, 100);
  touch_up();
  wait_ms(1000);
  check_list_rests_on(READ);
  CHECK_INT(s_writes, writes + 1);
}

static void interrupted_drag(void) {
  int (*const interrupts[])(void) = {notification, next_day, rename_water, restore_again};
  for (int i = 0; i < 4; i++) {
    touch_down(130, 200);
    touch_move(130, 130);
    CHECK(shown.list.rows[MEDITATE].top != BY_SHAPE(122, 98));
    interrupts[i]();
    int count = shown.overview.count;
    check_list_rests_on(READ);
    touch_move(130, 60);
    touch_up();
    wait_ms(1000);
    check_list_rests_on(READ);
    if (i == 3) CHECK_INT(count, 2);
  }
}

// It goes on from the nearest place to rest.
static void button_during_a_drag(void) {
  touch_down(130, 200);
  touch_move(130, 160); // Read is still mostly in view
  press(DOWN);
  touch_move(130, 60);
  touch_up();
  wait_ms(1000);
  check_list_rests_on(MEDITATE);
  press(UP);
  wait_ms(1000);
  touch_down(130, 200);
  touch_move(130, 160);
  int writes = s_writes;
  press(SELECT);
  touch_move(130, 60);
  touch_up();
  wait_ms(1000);
  check_list_rests_on(READ);
  CHECK_INT(s_writes, writes + 1);
}

// Read is out of view: it goes on from the middle row of where the list comes to rest.
static void down_during_a_long_drag(void) {
  touch_down(CENTER_X, 200);
  touch_move(CENTER_X, 100);
  press(DOWN);
  touch_up();
  wait_ms(1000);
  CHECK_INT(shown.view, LIST);
  CHECK_INT(shown.row, NO_SOCIAL_MEDIA);
}

// The notice covers the last habit; its level never changes there, also when it is the selected one.
static void taps_on_a_notice_in_a_scrolled_list(void) {
  press_times(DOWN, WATER);
  wait_ms(1000);
  CHECK_INT(shown.list.rows[WATER].bottom, BY_SHAPE(226, 216));
  int writes = s_writes;
  tap(CENTER_X, ON_NOTICE_Y); // without a notice
  CHECK_INT(s_writes, writes + 1);
  wait_ms(1000);

  send_import(2, 0, NULL, 0);
  wait_ms(QUIET_MS + 100);
  CHECK_STR(shown.notice, INTERRUPTED);
  writes = s_writes;
  tap(CENTER_X, ON_NOTICE_Y);
  wait_ms(500);
  CHECK_INT(s_writes, writes);
  CHECK_INT(shown.row, WATER);
  tap(CENTER_X, 180); // above it
  CHECK_INT(s_writes, writes + 1);
  wait_ms(500);

  // One that isn't selected yet is only selected.
  tap_row(STRETCH);
  wait_ms(500);
  scroll_to_end();
  CHECK_STR(shown.notice, INTERRUPTED);
  writes = s_writes;
  tap(CENTER_X, ON_NOTICE_Y);
  wait_ms(500);
  CHECK_INT(shown.row, WATER);
  CHECK_INT(s_writes, writes);
}

// The selected habit stands under the notice.
static void tap_where_a_notice_was(void) {
  press_times(DOWN, WATER);
  wait_ms(1000);
  send_import(2, 0, NULL, 0);
  wait_ms(QUIET_MS + 100);
  CHECK_STR(shown.notice, INTERRUPTED);
  int writes = s_writes;
  tap(CENTER_X, ON_NOTICE_Y);
  wait_ms(500);
  CHECK_INT(s_writes, writes);
  wait_ms(3000);
  CHECK_STR(shown.notice, "");
  tap(CENTER_X, ON_NOTICE_Y);
  CHECK_INT(s_writes, writes + 1);
}

// Ten habits from the opening screen: the list rests with its first row at 46, -30, -66, -102, -138, and
// at the end at -174; on the Time 2 at 30, -38, -68, -98 and -128.
static void roll_goes_on_from_the_finger(void) {
  static const struct {
    int speed, top, ms;
  } ROLLS[] = {
      {300, BY_SHAPE(-66, -98), BY_SHAPE(620, 780)},
      {1000, TEN_END, BY_SHAPE(510, 324)},
      {3000, TEN_END, BY_SHAPE(170, 108)},
  };
  ten_habits();
  int writes = s_writes;
  for (int i = 0; i < 3; i++) {
    flick(-ROLLS[i].speed);
    int top = first_top(), step = SCREEN_HEIGHT, elapsed = 0;
    CHECK_INT(top, BY_SHAPE(-4, -20)); // no jump at the lift: 60 px, 10 of them to get off its start
    while (elapsed < 2000) {
      int frames = shown.frames, before = top;
      int waited = 0;
      while (shown.frames == frames && waited < 50) {
        wait_ms(1);
        waited++;
      }
      if (shown.frames == frames) break;
      elapsed += waited;
      top = first_top();
      CHECK(top <= before);
      if (elapsed <= 40 && ROLLS[i].speed < 3000) { // the finger's own speed, a bit less already
        CHECK(before - top <= ROLLS[i].speed * waited / 1000 + 1);
        CHECK(before - top >= ROLLS[i].speed * waited / 1000 * 8 / 10 - 1);
      }
      if (waited >= 30) {
        CHECK(before - top <= step + 1);
        step = before - top;
      }
    }
    CHECK_INT(top, ROLLS[i].top);
    CHECK(elapsed >= ROLLS[i].ms - 1 && elapsed <= ROLLS[i].ms + 40);
    CHECK_INT(shown.row, READ);
    int frames = shown.frames;
    wait_ms(1000);
    CHECK_INT(shown.frames, frames);
    press(SELECT); // back to the first one
    wait_ms(1000);
  }
  CHECK_INT(s_writes, writes);
}

static void roll_stops_at_the_end(void) {
  ten_habits();
  flick(-3000);
  wait_ms(1000);
  CHECK_INT(first_top(), TEN_END);
  flick(-1000);
  wait_ms(1000);
  CHECK_INT(first_top(), TEN_END);
  flick(3000);
  wait_ms(1000);
  check_list_rests_on(READ);
  flick(1000);
  wait_ms(1000);
  check_list_rests_on(READ);
}

// Fast at first, but not at the end: it settles as before.
static void slow_lift_does_not_roll(void) {
  ten_habits();
  touch_down(130, 200);
  wait_ms(20);
  touch_move(130, 140);
  wait_ms(400);
  touch_up();
  wait_ms(160);
  CHECK_INT(first_top(), BY_SHAPE(-30, -38));
  int frames = shown.frames;
  wait_ms(1000);
  CHECK_INT(shown.frames, frames);
}

static void finger_stops_a_roll(void) {
  ten_habits();
  int writes = s_writes;
  for (int held = 0; held < 2; held++) {
    flick(-1000);
    wait_ms(120);
    int top = first_top();
    CHECK(top < BY_SHAPE(-30, -38) && top > TEN_END);
    touch_down(CENTER_X, 138);
    wait_ms(held ? 1000 : 60);
    CHECK_INT(first_top(), top);
    touch_up();
    wait_ms(200);
    int rest = first_top();
    CHECK((rest + BY_SHAPE(30, 38)) % BY_SHAPE(36, 30) == 0 && abs(rest - top) <= BY_SHAPE(18, 15));
    CHECK_INT(shown.view, LIST);
    CHECK_INT(shown.row, READ);
    wait_ms(1000);
    CHECK_INT(first_top(), rest);
    press(SELECT);
    wait_ms(1000);
    check_list_rests_on(READ);
  }

  // A drag moves it from where it stopped, and a new flick rolls on from there.
  flick(-1000);
  wait_ms(120);
  int top = first_top();
  touch_down(CENTER_X, 100);
  wait_ms(200);
  touch_move(CENTER_X, 120);
  CHECK_INT(first_top(), top + 10);
  touch_move(CENTER_X, 80);
  CHECK_INT(first_top(), top - 10);
  wait_ms(200);
  touch_up();
  wait_ms(1000);
  press(SELECT);
  wait_ms(1000);
  flick(-300);
  wait_ms(60);
  top = first_top();
  flick(-1000);
  CHECK_INT(first_top(), top - 50);
  wait_ms(1000);
  CHECK_INT(first_top(), TEN_END);
  // To the side it is a swipe, and leaves the app.
  flick(1000);
  wait_ms(60);
  swipe(60, 0, 100);
  CHECK(!app_open);
  CHECK_INT(s_writes, writes);
}

static void select_in_a_roll_goes_back(void) {
  ten_habits();
  int writes = s_writes;
  for (int ms = 0; ms <= 100; ms += 50) { // also while Read is still in view
    for (int held = 0; held < 2; held++) {
      flick(-300);
      wait_ms((uint32_t)ms);
      button_down(SELECT);
      wait_ms(held ? 2000 : 60);
      button_up(SELECT);
      wait_ms(1000);
      check_list_rests_on(READ);
    }
  }
  CHECK_INT(s_writes, writes);
  press(SELECT);
  CHECK_INT(s_writes, writes + 1);

  // Also when the selected one is whole in view where the roll is stopped.
  for (int i = 0; i < 4; i++) press(DOWN);
  wait_ms(1000);
  swipe(0, 36, 600);
  wait_ms(1000);
  flick(-300);
  wait_ms(33);
  CHECK(shown.list.rows[NO_SOCIAL_MEDIA].top >= 58);
  writes = s_writes;
  press(SELECT);
  wait_ms(1000);
  CHECK_INT(s_writes, writes);
  check_list_rests_on(NO_SOCIAL_MEDIA);

  // Not in the short settling after a slow drag: then the buttons act on it as ever.
  swipe(0, 30, 600);
  wait_ms(40);
  press(SELECT);
  CHECK_INT(s_writes, writes + 1);
  wait_ms(1000);
  swipe(0, -30, 600);
  wait_ms(40);
  press(DOWN);
  wait_ms(1000);
  check_list_rests_on(NO_SOCIAL_MEDIA + 1);
}

static void up_and_down_in_a_roll(void) {
  ten_habits();
  for (int down = 0; down < 2; down++) {
    flick(-1000);
    wait_ms(100);
    int middle = 0;
    for (int i = 0; i < SLOTS; i++) {
      const RowFrame *row = &shown.list.rows[i];
      if (row->shown && row->top <= CENTER_Y && row->bottom >= CENTER_Y) middle = i;
    }
    CHECK(middle > STRETCH);
    press(down ? DOWN : UP);
    wait_ms(1000);
    check_list_rests_on(down ? middle + 1 : middle - 1);
    press_times(UP, SLOTS);
    wait_ms(1000);
  }
  // Also with the selected habit still in view.
  flick(-300);
  CHECK(shown.list.rows[READ].shown);
  press(DOWN);
  wait_ms(1000);
  check_list_rests_on(BY_SHAPE(JOURNAL, NO_SOCIAL_MEDIA));
}

static void interrupted_roll(void) {
  int (*const interrupts[])(void) = {notification, next_day, rename_water, restore_again};
  ten_habits();
  for (int caught = 0; caught < 2; caught++) {
    for (int i = 0; i < 3 + caught; i++) {
      flick(-1000);
      wait_ms(100);
      if (caught) touch_down(130, 130);
      interrupts[i]();
      check_list_rests_on(READ);
      int frames = shown.frames;
      wait_ms(i == 3 ? 100 : 1000);
      if (i < 3) CHECK_INT(shown.frames, frames);
      if (caught) touch_up();
      wait_ms(1000);
      check_list_rests_on(READ);
    }
  }
  flick(-300);
  press(BACK);
  CHECK(!app_open);
  int frames = shown.frames;
  wait_ms(1000);
  CHECK_INT(shown.frames, frames);
}

// Without a finger or a button.
static void scrolled_list_goes_back(void) {
  int (*const changes[])(void) = {next_day, rename_water};
  for (int i = 0; i < 2; i++) {
    scroll_to_end();
    check_scrolled(READ);
    changes[i]();
    check_list_rests_on(READ);
    wait_ms(1000);
    check_list_rests_on(READ);
  }
}

static void swipe_right_is_back(void) {
  int writes = s_writes;
  go_to_month();
  swipe(29, 0, 100);
  wait_ms(1000);
  CHECK_INT(shown.view, MONTH);
  swipe(30, 0, 100);
  wait_ms(1000);
  CHECK_INT(shown.view, LIST);

  go_to_month();
  press(SELECT);
  CHECK_INT(shown.month.edited, 17);
  swipe(60, 0, 100);
  wait_ms(1000);
  CHECK_INT(shown.view, MONTH);
  CHECK_INT(shown.month.edited, NO_DAY);
  press(UP); // it is the month's button again
  CHECK_STR(shown.month.title, "November");
  swipe(60, 0, 100);
  wait_ms(1000);
  CHECK_INT(shown.view, LIST);

  swipe(29, 0, 100);
  CHECK(app_open);
  swipe(30, 0, 100);
  CHECK(!app_open);
  CHECK_INT(s_writes, writes);
}

static void other_swipes_do_nothing(void) {
  int writes = s_writes, frames = shown.frames;
  swipe(-60, 0, 100);
  swipe(40, 25, 100);
  wait_ms(1000);
  CHECK_INT(shown.frames, frames);
  go_to_month();
  frames = shown.frames;
  swipe(-60, 0, 100);
  swipe(40, 25, 100);
  swipe(0, 29, 100);
  wait_ms(1000);
  CHECK_INT(shown.frames, frames);
  CHECK(app_open);
  CHECK_INT(s_writes, writes);
}

static void swipes_change_the_month(void) {
  int writes = s_writes;
  go_to_month();
  int frames = shown.frames;
  swipe(0, -30, 100);
  wait_ms(1000);
  CHECK_INT(shown.frames, frames);
  swipe(0, 30, 100);
  CHECK(shown.earlier);
  wait_ms(1000);
  CHECK_STR(shown.month.title, "November");
  swipe(0, -30, 1000); // at any speed
  CHECK(!shown.earlier);
  wait_ms(1000);
  CHECK_STR(shown.month.title, "December");

  // A held button goes on when no editing ended.
  button_down(UP);
  swipe(0, -60, 100);
  wait_ms(300);
  CHECK_STR(shown.month.title, "November");
  wait_ms(400);
  button_up(UP);
  CHECK(strcmp(shown.month.title, "November") != 0);
  CHECK_INT(s_writes, writes);
}

static void swipes_while_editing(void) {
  int writes = s_writes;
  go_to_month();
  press(SELECT);
  int frames = shown.frames;
  swipe(0, -60, 100);
  wait_ms(1000);
  CHECK_INT(shown.frames, frames);
  CHECK_INT(shown.month.edited, 17);

  swipe(0, 60, 100);
  wait_ms(1000);
  CHECK_STR(shown.month.title, "November");
  CHECK_INT(shown.month.edited, NO_DAY);
  press(UP);
  wait_ms(1000);
  CHECK_STR(shown.month.title, "October");
  hold(UP, 650); // steps at 0 and 400 ms, and the next at 700: the months' pace
  wait_ms(1000);
  CHECK_STR(shown.month.title, "August");
  CHECK_INT(s_writes, writes);
}

static void touch_ends_celebration(void) {
  fill_all_but_journal();
  for (int touch = 0; touch < 3; touch++) { // a tap, a long press and a drag
    press(SELECT);
    if (touch > 0) press_times(SELECT, 2); // cleared, half and full again
    wait_ms(60);
    CHECK(shown.hopping);
    int writes = s_writes, buzzes = buzzed.started;
    touch_down(130, row_y(JOURNAL));
    CHECK(!shown.hopping);
    wait_ms(touch == 1 ? 600 : 100);
    if (touch == 2) touch_move(130, 60);
    touch_up();
    wait_ms(1000);
    CHECK_INT(shown.view, LIST);
    CHECK_INT(shown.row, JOURNAL);
    CHECK_INT(s_writes, writes);
    CHECK_INT(buzzed.started, buzzes);
    CHECK_INT(stored_level(JOURNAL, december(18)), 2);
  }
}

static int press_down_or_up(void) {
  int other = shown.row == 0 ? 1 : 0;
  press(other == 1 ? DOWN : UP);
  return other;
}

static void button_ends_a_touch(void) {
  check_ends_touch(press_down_or_up);
}

// Without that, each of these fingers would still swipe back.
static void month_buttons_end_a_touch(void) {
  button_down(SELECT);
  wait_ms(100);
  touch_down(130, BY_SHAPE(235, 221));
  wait_ms(450);
  touch_move(190, BY_SHAPE(235, 221));
  touch_up();
  button_up(SELECT);
  wait_ms(1000);
  CHECK_INT(shown.view, MONTH);

  touch_down(130, 130);
  press(SELECT);
  touch_move(190, 130);
  touch_up();
  CHECK_INT(shown.month.edited, 17);

  touch_down(130, 130);
  press(BACK);
  touch_move(190, 130);
  touch_up();
  wait_ms(1000);
  CHECK_INT(shown.view, MONTH);
  CHECK_INT(shown.month.edited, NO_DAY);

  touch_down(130, 130);
  press(BACK);
  touch_move(190, 130);
  touch_up();
  wait_ms(1000);
  CHECK_INT(shown.view, LIST);
  CHECK(app_open);
}

static int next_day(void) {
  static int day = 18;
  set_clock(december(++day), 12, 0, 0);
  return shown.row;
}

static void new_day_ends_a_touch(void) {
  check_ends_touch(next_day);
}

static int rename_water(void) {
  send_name(WATER, "Tea");
  return shown.row;
}

static void message_ends_a_touch(void) {
  check_ends_touch(rename_water);
}

static int restore_again(void) {
  s_import_run++;
  restore_two();
  return shown.row;
}

static void restore_ends_a_touch(void) {
  check_ends_touch(restore_again);
}

static int notification(void) {
  lose_focus();
  uncover();
  regain_focus();
  return shown.row;
}

static void lost_focus_ends_a_touch(void) {
  check_ends_touch(notification);
}

// The touches are the notification's, also one that is still down when it goes away.
static void touches_under_a_notification(void) {
  int writes = s_writes;
  lose_focus();
  tap_row(READ);
  tap_row(MEDITATE);
  swipe(0, -100, 100);
  swipe(60, 0, 100);
  touch_down(CENTER_X, row_y(MEDITATE));
  wait_ms(1000);
  touch_up();
  uncover();
  tap_row(READ); // the second tap of two that dismiss it
  touch_down(CENTER_X, row_y(READ));
  regain_focus();
  touch_up();
  wait_ms(1000);
  CHECK(app_open);
  CHECK_INT(shown.view, LIST);
  CHECK_INT(shown.row, READ);
  CHECK_INT(s_writes, writes);
  CHECK_INT(buzzed.started, 0);
  tap_row(MEDITATE);
  wait_ms(500);
  CHECK_INT(shown.row, MEDITATE);
}

// One press is one step, whatever a finger does meanwhile.
static void touch_under_a_held_select(void) {
  for (int touch = 0; touch < 4; touch++) { // a tap on its row, one on another, a drag, a swipe
    int writes = s_writes, level = shown.overview.habits[READ].level;
    button_down(SELECT);
    if (touch == 0) tap_row(READ);
    if (touch == 1) tap_row(MEDITATE);
    if (touch == 2) swipe(0, -100, 100);
    if (touch == 3) swipe(60, 0, 100);
    CHECK_INT(s_writes, writes);
    wait_ms(100);
    button_up(SELECT);
    wait_ms(2000);
    CHECK(app_open);
    CHECK_INT(shown.view, LIST);
    CHECK_INT(shown.row, READ);
    CHECK_INT(shown.overview.habits[READ].level, (level + 1) % 3);
  }
  // One that goes on after the release stays ignored.
  button_down(SELECT);
  touch_down(CENTER_X, row_y(MEDITATE));
  button_up(SELECT);
  int writes = s_writes;
  wait_ms(1000);
  touch_move(CENTER_X, CENTER_Y - 100);
  touch_up();
  wait_ms(1000);
  CHECK_INT(shown.view, LIST);
  CHECK_INT(shown.row, READ);
  CHECK_INT(s_writes, writes);
  // And the hold still opens the month.
  button_down(SELECT);
  tap_row(MEDITATE);
  wait_ms(1500);
  CHECK_INT(shown.view, MONTH);
  button_up(SELECT);
}

// Its release can get lost: when its hold opens the month, and to a notification.
static void touch_after_a_held_select(void) {
  go_to_month();
  swipe(60, 0, 100);
  wait_ms(1000);
  CHECK_INT(shown.view, LIST);
  tap_row(MEDITATE);
  wait_ms(1000);
  CHECK_INT(shown.row, MEDITATE);

  button_down(SELECT);
  lose_focus();
  uncover();
  regain_focus();
  tap_row(READ);
  wait_ms(1000);
  CHECK_INT(shown.row, READ);
}

// Down the screen, with a start to the right.
static void curved_drag_is_no_swipe(void) {
  touch_down(100, 60);
  touch_move(112, 62);
  touch_move(120, 110);
  touch_move(135, 210);
  touch_up();
  wait_ms(1000);
  CHECK(app_open);
  CHECK_INT(shown.view, LIST);
  CHECK_INT(shown.row, READ);
}

// They go to the habit under it.
static void touches_on_a_notice(void) {
  s_failing_write = KEY_HABITS + READ;
  press(SELECT);
  CHECK_STR(shown.notice, "Not saved");
  int row = layout_row_at(&shown.list, CENTER_X, ON_NOTICE_Y);
  CHECK(row != NO_ROW && row != READ);
  int level = shown.overview.habits[row].level;
  tap(CENTER_X, ON_NOTICE_Y);
  wait_ms(500);
  CHECK_STR(shown.notice, "Not saved");
  CHECK_INT(shown.row, row);
  CHECK_INT(shown.overview.habits[row].level, level);

  // It is the selected one now, and the list may have moved it: another is under the notice, or none.
  press_times(UP, SLOTS);
  wait_ms(500);
  row = layout_row_at(&shown.list, CENTER_X, ON_NOTICE_Y);
  int writes = s_writes;
  touch_down(CENTER_X, ON_NOTICE_Y);
  wait_ms(1000);
  touch_up();
  CHECK_INT(shown.view, MONTH);
  CHECK_INT(shown.row, row);
  CHECK_INT(s_writes, writes);
}

static void tap_during_a_restore(void) {
  send_import(2, 0, NULL, 0);
  tap(130, 80);
  CHECK_INT(stored_level(READ, december(18)), 2);
  check_saved("180");
}

static void touches_without_habits(void) {
  CHECK_INT(shown.overview.count, 0);
  int writes = s_writes;
  for (int y = 10; y < SCREEN_HEIGHT; y += 40) tap(130, y);
  touch_down(130, 138);
  wait_ms(1000);
  touch_up();
  swipe(0, 100, 100);
  swipe(0, -100, 100);
  wait_ms(1000);
  CHECK_INT(shown.view, LIST);
  CHECK_INT(s_writes, writes);
  CHECK_INT(buzzed.started, 0);
  swipe(40, 0, 100);
  CHECK(!app_open);
}

static void touches_that_do_not_count(void) {
  int writes = s_writes;
  touch_ignored = true;
  tap(130, 80);
  tap(130, 138);
  swipe(60, 0, 100);
  wait_ms(1000);
  CHECK(app_open);
  CHECK_INT(shown.row, READ);
  CHECK_INT(s_writes, writes);
}

// The window slides away for a moment, and the touches still come.
static void touch_after_leaving(void) {
  int writes = s_writes;
  swipe(60, 0, 100);
  CHECK(!app_open);
  tap(130, 80);
  touch_down(130, 80);
  wait_ms(1000);
  touch_up();
  CHECK_INT(s_writes, writes);
  CHECK_INT(buzzed.started, 0);
}

// Changing days in the month. December: the 16th has level 0.

// Without a cursor a long press does nothing, and a tap only ever moves the cursor.
static void tap_places_the_cursor(void) {
  go_to_month();
  Seen seen = seen_now();
  touch_down(ON_16TH);
  wait_ms(1000);
  touch_up();
  wait_ms(1000);
  check_nothing_since(seen);

  tap(ON_16TH);
  CHECK_INT(shown.month.edited, 15);
  CHECK_STR(shown.month.title, "Wed 16 Dec");
  CHECK_STR(shown.month.summary, "Edit days");
  check_nothing_saved_since(seen);
  seen = seen_now();
  tap(ON_16TH);
  wait_ms(1000);
  check_nothing_since(seen);

  tap(ON_11TH); // before the first day
  CHECK_INT(shown.month.edited, 10);
  CHECK_INT(shown.month.levels[10], 0);
  CHECK_INT(shown.month.levels[9], DAY_BEFORE);
  static const int LATER[][2] = { // the 25th and the 31st: today
      {BY_SHAPE(155, 126), BY_SHAPE(160, 143)},
      {BY_SHAPE(130, 100), BY_SHAPE(181, 163)},
  };
  for (int i = 0; i < 2; i++) {
    tap(ON_16TH);
    tap(LATER[i][0], LATER[i][1]);
    CHECK_STR(shown.month.title, "Today, 18 Dec");
  }
  tap(ON_16TH);
  wait_ms(100);
  tap(ON_11TH);
  CHECK_STR(shown.month.title, "Fri 11 Dec");
  check_nothing_saved_since(seen);
}

static void taps_beside_the_days(void) {
  static const int BESIDE[][2] = {
      {BY_SHAPE(130, 100), BY_SHAPE(30, 20)},
      {BY_SHAPE(130, 100), BY_SHAPE(61, 48)},
      {BY_SHAPE(130, 100), BY_SHAPE(84, 71)},
      {BY_SHAPE(130, 100), BY_SHAPE(217, 198)},
      {BY_SHAPE(10, 3), BY_SHAPE(97, 83)},
  };
  static const int EDGES[][2] = {
      {BY_SHAPE(130, 100), BY_SHAPE(85, 72)},
      {BY_SHAPE(130, 100), BY_SHAPE(216, 197)},
      {BY_SHAPE(11, 4), BY_SHAPE(97, 83)},
  };
  go_to_month();
  for (int editing = 0; editing < 2; editing++) {
    Seen seen = seen_now();
    for (int i = 0; i < 5; i++) {
      tap(BESIDE[i][0], BESIDE[i][1]);
      wait_ms(500);
    }
    check_nothing_since(seen);
    for (int i = 0; i < 3; i++) {
      tap(EDGES[i][0], EDGES[i][1]);
      CHECK(shown.month.edited != NO_DAY);
      press(BACK);
      CHECK_INT(shown.month.edited, NO_DAY);
    }
    tap(ON_16TH);
  }
}

static void taps_while_a_month_moves(void) {
  hold(SELECT, 550);
  CHECK_INT(shown.view, OPENING);
  tap(ON_16TH);
  wait_ms(1000);
  CHECK_INT(shown.view, MONTH);
  CHECK_INT(shown.month.edited, NO_DAY);
  swipe(0, 60, 100);
  wait_ms(50);
  tap(ON_16TH);
  wait_ms(1000);
  CHECK_STR(shown.month.title, "November");
  CHECK_INT(shown.month.edited, NO_DAY);
  swipe(0, 60, 100);
  wait_ms(300);
  tap(ON_16TH);
  CHECK_STR(shown.month.title, "Wed 14 Oct");
}

// The cursor is already on the last day of the month that slides in.
static void hold_while_a_month_moves(void) {
  go_to_month();
  tap(ON_1ST);
  CHECK_STR(shown.month.title, "Tue 1 Dec");
  Seen seen = seen_now();
  press(UP);
  wait_ms(100);
  touch_down(ON_16TH);
  wait_ms(500);
  CHECK_STR(shown.month.title, "Mon 30 Nov");
  CHECK_INT(shown.month.levels[29], 0);
  check_nothing_saved_since(seen);
  wait_ms(1000);
  touch_up();
  wait_ms(500);
  CHECK_STR(shown.month.title, "Mon 30 Nov");
  CHECK_INT(shown.month.levels[29], 0);
  check_nothing_saved_since(seen);

  hold_at(ON_16TH, 600); // at rest it does change that day
  CHECK_INT(s_writes, seen.writes + 1);
  CHECK_INT(shown.month.levels[29], 1);
}

// The finger may lie anywhere: the day under the cursor changes, once.
static void hold_changes_the_day(void) {
  static const char *const BUZZES[] = {"60", "180", "40"}; // the last one clears
  go_to_month();
  tap(ON_16TH);
  for (int i = 0; i < 3; i++) {
    Seen seen = seen_now();
    touch_down(130, 200);
    wait_ms(499);
    check_nothing_since(seen);
    wait_ms(1);
    CHECK_INT(s_writes, seen.writes + 1);
    CHECK_INT(buzzed.started, seen.buzzes + 1);
    CHECK_STR(buzzed.pattern, BUZZES[i]);
    CHECK_INT(shown.month.levels[15], (i + 1) % 3);
    wait_ms(2500);
    touch_up();
    wait_ms(500);
    CHECK_INT(s_writes, seen.writes + 1);
    CHECK_INT(buzzed.started, seen.buzzes + 1);
    CHECK_INT(stored_level(READ, december(16)), (i + 1) % 3);
    CHECK_STR(shown.month.title, "Wed 16 Dec");
  }
}

static void hold_beside_the_cursor(void) {
  static const int PLACES[][2] = {
      {ON_11TH},
      {BY_SHAPE(130, 100), BY_SHAPE(61, 48)},
      {BY_SHAPE(130, 100), BY_SHAPE(230, 222)},
  };
  go_to_month();
  tap(ON_16TH);
  for (int i = 0; i < 3; i++) {
    hold_at(PLACES[i][0], PLACES[i][1], 600);
    CHECK_INT(stored_level(READ, december(16)), (i + 1) % 3);
    CHECK_INT(stored_level(READ, december(11)), 0);
    CHECK_INT(shown.month.edited, 15);
  }
  Seen seen = seen_now();
  hold_at(BY_SHAPE(130, 2), BY_SHAPE(5, 100), 1000); // in the black edge: the Time 2 has none at the top
  check_nothing_since(seen);

  press(BACK);
  press(SELECT);
  hold_at(130, 200, 600);
  CHECK_INT(stored_level(READ, december(18)), 2);

  // One before the first day makes it that.
  CHECK_INT(shown.month.levels[11], 2);
  tap(ON_11TH);
  hold_at(130, 200, 600);
  CHECK_INT(stored_level(READ, december(11)), 1);
  tap(ON_16TH);
  CHECK_INT(shown.month.levels[10], 1);
}

// Too short, or a finger that moved: with a cursor, nothing but the cursor changes.
static void other_touches_change_no_day(void) {
  go_to_month();
  tap(ON_16TH);
  Seen seen = seen_now();
  hold_at(130, 200, 400);
  hold_at(130, 200, 499);
  static const int OFF[][2] = {{11, 0}, {-11, 0}, {0, 11}, {0, -11}};
  for (int i = 0; i < 4; i++) {
    touch_down(130, 130);
    wait_ms(300);
    touch_move(130 + OFF[i][0], 130 + OFF[i][1]);
    wait_ms(2000);
    touch_up();
  }
  swipe(-60, 0, 100);
  swipe(-60, 0, 2000);
  swipe(0, 29, 100);
  swipe(40, 25, 100);
  wait_ms(1000);
  check_nothing_since(seen);
  CHECK_INT(shown.month.edited, 15);
  for (int y = 1; y < SCREEN_HEIGHT; y += 12) {
    for (int x = 1; x < SCREEN_WIDTH; x += 12) {
      tap(x, y);
      tap(x, y);
    }
  }
  CHECK(shown.month.edited != NO_DAY);
  check_nothing_saved_since(seen);
}

static void rest_of_a_hold_does_nothing(void) {
  static const int MOVES[][2] = {{0, 60}, {0, -60}, {60, 0}};
  go_to_month();
  swipe(0, 60, 100); // November, with a month on both sides
  wait_ms(1000);
  tap(ON_16TH);
  CHECK_STR(shown.month.title, "Wed 11 Nov");
  for (int i = 0; i < 3; i++) {
    touch_down(130, 130);
    wait_ms(500);
    CHECK_INT(stored_level(READ, day_number(2026, 11, 11)), (i + 1) % 3);
    Seen seen = seen_now();
    touch_move(130 + MOVES[i][0], 130 + MOVES[i][1]);
    wait_ms(100);
    touch_up();
    wait_ms(1000);
    CHECK_STR(shown.month.title, "Wed 11 Nov");
    check_nothing_saved_since(seen);
  }
}

static void hold_from_the_list_changes_no_day(void) {
  Seen seen = seen_now();
  touch_down(130, row_y(STRETCH));
  wait_ms(2000);
  touch_up();
  wait_ms(1000);
  CHECK_INT(shown.view, MONTH);
  CHECK_INT(shown.month.edited, NO_DAY);
  CHECK_INT(s_writes, seen.writes);
  CHECK_INT(buzzed.started, seen.buzzes + 1); // the opening's
}

static void swipes_after_a_tap(void) {
  go_to_month();
  Seen saved = seen_now();
  tap(ON_16TH);
  Seen seen = seen_now();
  swipe(0, -60, 100);
  wait_ms(1000);
  check_nothing_since(seen);
  CHECK_INT(shown.month.edited, 15);
  swipe(30, 0, 100);
  wait_ms(1000);
  CHECK_STR(shown.month.title, "December");
  CHECK_INT(shown.month.edited, NO_DAY);
  tap(ON_16TH);
  swipe(0, 60, 100);
  wait_ms(1000);
  CHECK_STR(shown.month.title, "November");
  CHECK_INT(shown.month.edited, NO_DAY);
  hold_at(ON_16TH, 1000);
  CHECK_INT(shown.month.edited, NO_DAY);
  check_nothing_saved_since(saved);
  tap(ON_16TH);
  hold_at(130, 200, 600);
  CHECK_INT(stored_level(READ, day_number(2026, 11, 11)), 1);
}

static void buttons_after_a_tap(void) {
  go_to_month();
  tap(ON_16TH);
  press(UP);
  CHECK_STR(shown.month.title, "Tue 15 Dec");
  press_times(DOWN, 2);
  CHECK_STR(shown.month.title, "Yesterday, 17 Dec");
  press(UP);
  press(SELECT);
  CHECK_INT(stored_level(READ, december(16)), 1);
  hold(UP, 650); // steps at 0, 400, 500 and 600 ms
  CHECK_STR(shown.month.title, "Sat 12 Dec");

  // A tap before Up repeats: it goes on from there.
  Seen seen = seen_now();
  button_down(UP);
  tap(ON_16TH);
  CHECK_STR(shown.month.title, "Wed 16 Dec");
  wait_ms(350);
  CHECK_STR(shown.month.title, "Tue 15 Dec");
  touch_down(130, 200); // each step ends the touch
  wait_ms(1000);
  touch_up();
  button_up(UP);
  check_nothing_saved_since(seen);

  press(BACK);
  CHECK_INT(shown.view, MONTH);
  CHECK_INT(shown.month.edited, NO_DAY);
  press(BACK);
  wait_ms(1000);
  CHECK_INT(shown.view, LIST);
}

// Its own job, once, and the finger that was down before it does nothing more.
static void button_ends_a_hold(void) {
  static const ButtonId BUTTONS[] = {UP, DOWN, SELECT, BACK};
  static const char *const TITLES[] = {"Tue 15 Dec", "Yesterday, 17 Dec", "Wed 16 Dec", "December"};
  go_to_month();
  for (int i = 0; i < 4; i++) {
    tap(ON_16TH);
    int writes = s_writes;
    touch_down(130, 200);
    wait_ms(200);
    press(BUTTONS[i]);
    wait_ms(1000);
    touch_up();
    CHECK_STR(shown.month.title, TITLES[i]);
    CHECK_INT(s_writes, writes + (BUTTONS[i] == SELECT));
  }
  CHECK_INT(shown.view, MONTH);
}

// One press is one step here too.
static void hold_under_a_held_select(void) {
  go_to_month();
  tap(ON_16TH);
  for (int late = 0; late < 2; late++) { // the finger lifts before Select, or after it
    int writes = s_writes;
    button_down(SELECT);
    wait_ms(500);
    touch_down(130, 200);
    wait_ms(1000);
    if (!late) touch_up();
    wait_ms(500);
    button_up(SELECT);
    if (late) wait_ms(1000);
    if (late) touch_up();
    CHECK_INT(s_writes, writes + 1);
    CHECK_INT(stored_level(READ, december(16)), late + 1);
  }
  hold_at(130, 200, 600);
  CHECK_INT(stored_level(READ, december(16)), 0);

  // A notification can keep the release.
  button_down(SELECT);
  notification();
  hold_at(130, 200, 600);
  CHECK_INT(stored_level(READ, december(16)), 2);
}

static void interrupted_hold(void) {
  int (*const interrupts[])(void) = {notification, rename_water, next_day};
  go_to_month();
  press(SELECT);
  int writes = 0;
  for (int i = 0; i < 3; i++) {
    touch_down(130, 200);
    wait_ms(300);
    interrupts[i]();
    writes = s_writes;
    int buzzes = buzzed.started;
    wait_ms(1000);
    touch_up();
    CHECK_INT(s_writes, writes);
    CHECK_INT(buzzed.started, buzzes);
    CHECK_INT(shown.month.edited, 17);
    CHECK_INT(stored_level(READ, december(18)), 1);
  }
  CHECK_STR(shown.month.title, "Yesterday, 18 Dec");
  hold_at(130, 200, 600);
  CHECK_INT(s_writes, writes + 1);
  CHECK_INT(stored_level(READ, december(18)), 2);
  CHECK_INT(stored_level(READ, december(19)), 0);
}

static int remove_read(void) {
  send_name(READ, "");
  return shown.row;
}

static void month_closes_under_a_hold(void) {
  int (*const closes[])(void) = {remove_read, restore_again};
  for (int i = 0; i < 2; i++) {
    go_to_month();
    tap(ON_16TH);
    touch_down(130, 130);
    wait_ms(300);
    closes[i]();
    Seen seen = seen_now();
    wait_ms(1000);
    touch_up();
    wait_ms(1000);
    CHECK_INT(shown.view, LIST);
    check_nothing_saved_since(seen);
  }
}

static void hold_not_saved(void) {
  go_to_month();
  tap(ON_16TH);
  s_failing_write = KEY_HABITS + READ;
  hold_at(130, 200, 600);
  check_not_saved("Not saved", 1);
  CHECK_INT(shown.month.levels[15], 1);
  CHECK_INT(stored_level(READ, december(16)), 0);
  // The notice covers no day.
  tap(ON_11TH);
  CHECK_STR(shown.notice, "Not saved");
  CHECK_INT(shown.month.edited, 10);
  hold_at(130, 200, 600);
  check_not_saved("Not saved", 2);
  CHECK_INT(shown.month.levels[10], 1);

  // The older days go first.
  set_clock(december(19), 12, 0, 0);
  tap(BY_SHAPE(180, 152), BY_SHAPE(139, 123));
  CHECK_STR(shown.month.title, "Today, 19 Dec");
  hold_at(130, 200, 600);
  check_not_saved("Not saved", 3);
  CHECK_INT(shown.month.levels[18], 0);
  s_failing_write = -1;
  hold_at(130, 200, 600);
  CHECK_INT(stored_level(READ, december(16)), 1);
  CHECK_INT(stored_level(READ, december(19)), 1);
}

static void hold_in_quiet_time(void) {
  quiet_time = true;
  go_to_month();
  tap(ON_16TH);
  for (int i = 0; i < 3; i++) hold_at(130, 200, 600);
  hold_at(130, 200, 600);
  CHECK_INT(stored_level(READ, december(16)), 1);
  CHECK_INT(buzzed.started, 0);
}

static void tap_on_a_day_too_old(void) {
  go_to_month();
  hold(UP, FAR_BACK_MS);
  wait_ms(1000);
  CHECK_STR(shown.month.title, "August 2025");
  int writes = s_writes;
  tap(ON_16TH);
  check_not_saved("Too old to change", 1);
  CHECK_INT(shown.month.edited, NO_DAY);
  hold_at(130, 200, 1000);
  CHECK_INT(s_writes, writes);
}

static void tap_before_the_window(void) {
  go_to_month();
  int writes = s_writes;
  tap(ON_16TH);
  check_not_saved("Wrong date? Not saved", 1);
  CHECK_INT(shown.month.edited, NO_DAY);
  CHECK_INT(s_writes, writes);
}

static void failed_write_is_told(void) {
  s_failing_write = KEY_HABITS + READ;
  press(SELECT);
  CHECK_INT(shown.overview.habits[READ].level, 2);
  CHECK_INT(stored_level(READ, december(18)), 1);
  check_not_saved("Not saved", 1);
  wait_ms(2900);
  CHECK_STR(shown.notice, "Not saved");
  wait_ms(100);
  CHECK_STR(shown.notice, "");
}

static void notice_starts_again(void) {
  s_failing_write = KEY_HABITS + READ;
  press(SELECT);
  wait_ms(2000);
  press(SELECT);
  wait_ms(2900);
  CHECK_STR(shown.notice, "Not saved");
  wait_ms(200);
  CHECK_STR(shown.notice, "");
}

static void no_new_day_before_the_old_one_is_stored(void) {
  s_failing_write = KEY_HABITS + READ;
  press(SELECT);
  set_clock(december(19), 12, 0, 0);
  wait_ms(4000);
  CHECK_STR(shown.notice, "");
  press(SELECT);
  check_not_saved("Not saved", 2);
  CHECK_STR(shown.overview.today, "2026-12-19");
  CHECK_INT(shown.overview.habits[READ].level, 0);

  s_failing_write = -1;
  press(SELECT);
  CHECK_INT(stored_level(READ, december(19)), 1);
  CHECK_INT(stored_level(READ, december(18)), 2);
}

static void another_habit_is_saved(void) {
  select_unsaved_read();
  press(DOWN);
  press(SELECT);
  check_saved("60");
  CHECK_INT(stored_level(MEDITATE, december(18)), 1);
  press(SELECT);
  check_saved("180");
  CHECK_INT(stored_level(MEDITATE, december(18)), 2);
  CHECK_INT(stored_level(READ, december(18)), 1);
}

static void another_habit_is_saved_in_its_month(void) {
  select_unsaved_read();
  press(DOWN);
  go_to_month();
  press_times(SELECT, 2);
  check_saved("60");
  CHECK_STR(shown.month.title, "Today, 18 Dec");
  CHECK_INT(stored_level(MEDITATE, december(18)), 1);
}

static void another_habit_is_saved_on_a_new_day(void) {
  select_unsaved_read();
  set_clock(december(19), 12, 0, 0);
  wait_ms(1000);
  press(DOWN);
  press(SELECT);
  check_saved("60");
  CHECK_INT(stored_level(MEDITATE, december(19)), 1);
}

// While the clock was wrong.
static void added_in_2028(void) {
  Habit habit = sample_habit(READ, day_number(2028, 1, 22));
  store_habit(READ, &habit);
}

static void today_is_before_the_window(void) {
  int writes = s_writes;
  press(SELECT);
  check_not_saved("Wrong date? Not saved", 1);
  wait_ms(4000);
  CHECK_STR(shown.notice, "");

  go_to_month();
  press(SELECT);
  check_not_saved("Wrong date? Not saved", 2);
  CHECK_INT(shown.month.edited, NO_DAY);
  CHECK_INT(s_writes, writes);
}

static void done_since_august_2025(void) {
  int32_t first = day_number(2025, 8, 5);
  Habit habit = sample_habit(READ, first);
  habit_set_level(&habit, first, 1);
  habit_set_level(&habit, december(18), 1);
  store_habit(READ, &habit);

  uint8_t days[DAYS_BYTES] = {0}, bytes[ARCHIVE_BYTES];
  ring_set_level(days, first, 1);
  encode_archive(days, bytes);
  put((uint32_t)(KEY_ARCHIVE + first / BLOCK_DAYS), bytes, sizeof(bytes));
}

static void too_old_to_change(void) {
  go_to_month();
  hold(UP, FAR_BACK_MS);
  CHECK_STR(shown.month.title, "August 2025");
  CHECK_STR(shown.month.summary, "1 of 27 days");
  press(SELECT);
  check_not_saved("Too old to change", 1);
  CHECK_STR(shown.month.title, "August 2025");
  CHECK_INT(shown.month.edited, NO_DAY);
}

// The celebration.

static void dots_celebrate(void) {
  fill_all_but_journal();
  CHECK(!shown.hopping);
  press(SELECT);
  CHECK_INT(stored_level(JOURNAL, december(18)), 2);
  wait_ms(60);
  CHECK(shown.hopping);
  wait_ms(1040); // the end of the last hop
  CHECK(shown.hopping);
  wait_ms(100);
  CHECK(!shown.hopping);
}

static void select_down_ends_celebration(void) {
  fill_all_but_journal();
  press(SELECT);
  wait_ms(60);
  CHECK(shown.hopping);
  button_down(SELECT);
  CHECK(!shown.hopping);
  CHECK_INT(stored_level(JOURNAL, december(18)), 2);
  wait_ms(40);
  CHECK(!shown.hopping);
  button_up(SELECT);
  CHECK_INT(stored_level(JOURNAL, december(18)), 0);
}

static void down_ends_celebration(void) {
  fill_all_but_journal();
  press(SELECT);
  wait_ms(60);
  CHECK(shown.hopping);
  button_down(DOWN);
  CHECK(!shown.hopping);
  button_up(DOWN);
  wait_ms(1000);
  CHECK_INT(shown.row, NO_SOCIAL_MEDIA);
}

static void down_at_the_end_ends_celebration(void) {
  fill_all_but_journal();
  press(SELECT);
  press_times(DOWN, 2);
  press_times(SELECT, 2); // Water: cleared and filled
  wait_ms(60);
  CHECK(shown.hopping);
  button_down(DOWN);
  CHECK(!shown.hopping);
  CHECK_INT(shown.row, WATER);
}

static void back_ends_celebration(void) {
  fill_all_but_journal();
  press(SELECT);
  wait_ms(60);
  CHECK(shown.hopping);
  button_down(BACK);
  CHECK(!shown.hopping);
  CHECK(!app_open);
}

static void no_celebration_when_not_saved(void) {
  fill_all_but_journal();
  s_failing_write = KEY_HABITS + JOURNAL;
  press(SELECT);
  CHECK_INT(shown.overview.habits[JOURNAL].level, 2);
  CHECK_STR(shown.notice, "Not saved");
  wait_ms(60);
  CHECK(!shown.hopping);
}

static void dots_celebrate_beside_an_unsaved_habit(void) {
  s_failing_write = KEY_HABITS + READ;
  fill_all_but_journal();
  wait_ms(3100);
  press(SELECT);
  check_saved("180");
  wait_ms(60);
  CHECK(shown.hopping);
  CHECK_INT(stored_level(JOURNAL, december(18)), 2);
  CHECK_INT(stored_level(READ, december(18)), 1);
}

static void message_ends_celebration(void) {
  fill_all_but_journal();
  press(SELECT);
  wait_ms(60);
  add_text(MESSAGE_KEY_Name + READ, "Books"); // without a format
  send_message();
  wait_ms(40);
  CHECK(shown.hopping);
  send_name(READ, "Books");
  CHECK_STR(shown.overview.habits[READ].name, "Books");
  CHECK(!shown.hopping);
  wait_ms(100);
  CHECK(!shown.hopping);
}

static void new_day_ends_celebration(void) {
  fill_all_but_journal();
  set_clock(december(19), 3, 59, 59);
  press(SELECT); // at 40 ms
  wait_ms(959);
  CHECK(shown.hopping);
  CHECK_INT(shown.overview.habits[JOURNAL].level, 2);
  wait_ms(1);
  CHECK(!shown.hopping);
  CHECK_INT(shown.overview.habits[JOURNAL].level, 0);
}

static void no_celebration_in_the_month(void) {
  fill_all_but_journal();
  go_to_month();
  press(SELECT);
  int frames = shown.frames;
  press(SELECT);
  CHECK_INT(stored_level(JOURNAL, december(18)), 2);
  wait_ms(1000);
  CHECK_INT(shown.frames, frames + 1);

  press_times(BACK, 2);
  for (int i = 0; i < 100; i++) {
    wait_ms(10);
    CHECK(!shown.hopping);
  }
  CHECK_INT(shown.view, LIST);
}

static void no_celebration_without_a_header(void) {
  fill_all_but_journal();
  add_number(MESSAGE_KEY_Format, TUPLE_INT, 4, 1);
  add_number(MESSAGE_KEY_Header, TUPLE_INT, 4, 1);
  send_message();
  CHECK(!shown.list.header_line.shown);
  int frames = shown.frames, top = shown.list.rows[JOURNAL].top;
  press(SELECT);
  wait_ms(1000);
  CHECK_INT(shown.overview.habits[JOURNAL].level, 2);
  CHECK(shown.frames > frames && shown.frames <= frames + 2);
  CHECK_INT(shown.list.rows[JOURNAL].top, top);
}

// The month view.

static void months_slide(void) {
  go_to_month();
  CHECK_STR(shown.month.summary, "Streak 2, best 4");
  press(UP);
  CHECK_STR(shown.month.title, "November");
  CHECK_STR(shown.month.summary, "Not started yet");
  CHECK_STR(shown.month_before.title, "December");
  CHECK(shown.earlier);
  wait_ms(1000);
  press(DOWN);
  CHECK_STR(shown.month.title, "December");
  CHECK_STR(shown.month_before.title, "November");
  CHECK(!shown.earlier);
  wait_ms(1000);

  press(UP);
  press(BACK);
  CHECK_INT(shown.view, OPENING);
  CHECK_STR(shown.month.title, "December");
  CHECK(shown.progress > PROGRESS_ONE / 2);
  wait_ms(240);
  CHECK_INT(shown.view, OPENING);
  CHECK(shown.progress < PROGRESS_ONE / 2);
  wait_ms(1000);
  CHECK_INT(shown.view, LIST);

  int writes = s_writes;
  go_to_month(); // Select has the list's hold again
  CHECK_INT(s_writes, writes);
  press(BACK);
  CHECK(app_open);
  press(BACK);
  CHECK(!app_open);
}

static void editing_steps_days(void) {
  go_to_month();
  press(SELECT);
  CHECK_STR(shown.month.title, "Today, 18 Dec");
  CHECK_STR(shown.month.summary, "Edit days");
  press(DOWN);
  CHECK_STR(shown.month.title, "Today, 18 Dec");

  press(UP);
  CHECK_STR(shown.month.title, "Yesterday, 17 Dec");
  press(SELECT);
  CHECK_INT(stored_level(READ, december(17)), 0);
  CHECK_INT(buzzed.started, 0);
  press(UP);
  press(SELECT);
  CHECK_INT(stored_level(READ, december(16)), 1);
  CHECK_STR(buzzed.pattern, "60");
  CHECK_INT(stored_level(READ, december(18)), 1);
}

static void held_up_steps_days(void) {
  go_to_month();
  press(SELECT);
  press_times(UP, 2);
  CHECK_STR(shown.month.title, "Wed 16 Dec");
  button_down(UP); // steps at 0, 400, 500 and 600 ms
  wait_ms(499);
  CHECK_STR(shown.month.title, "Mon 14 Dec");
  wait_ms(1);
  CHECK_STR(shown.month.title, "Sun 13 Dec");
  wait_ms(150);
  button_up(UP);
  CHECK_STR(shown.month.title, "Sat 12 Dec");

  press(BACK);
  CHECK_INT(shown.view, MONTH);
  CHECK_STR(shown.month.title, "December");
  CHECK_INT(shown.month.edited, NO_DAY);
  press(BACK);
  wait_ms(1000);
  CHECK_INT(shown.view, LIST);
}

static void held_up_goes_on_after_a_level(void) {
  go_to_month();
  press(SELECT);
  button_down(UP); // steps at 0, 400 and 500 ms
  wait_ms(450);
  CHECK_STR(shown.month.title, "Wed 16 Dec");
  press(SELECT);
  CHECK_INT(stored_level(READ, december(16)), 1);
  wait_ms(20);
  CHECK_STR(shown.month.title, "Tue 15 Dec");
  button_up(UP);
}

static void held_up_steps_months(void) {
  go_to_month();
  button_down(UP); // steps at 0, 400 and 700 ms
  wait_ms(699);
  CHECK_STR(shown.month.title, "October");
  wait_ms(1);
  button_up(UP);
  CHECK_STR(shown.month.title, "September");
  wait_ms(1000);
  press(SELECT);
  CHECK_STR(shown.month.title, "Wed 30 Sep");
  int frames = shown.frames;
  press(DOWN);
  CHECK_STR(shown.month.title, "Thu 1 Oct");
  CHECK(!shown.earlier);
  wait_ms(1000);
  CHECK(shown.frames > frames + 2); // a slide

  press(BACK);
  CHECK_STR(shown.month.title, "October");
  hold(UP, 700);
  CHECK_STR(shown.month.title, "July");
}

// Added on 9 September 2026, with one earlier day filled in.
static void read_since_september_2025(void) {
  Habit habit = sample_habit(READ, day_number(2026, 9, 9));
  habit_set_level(&habit, day_number(2025, 9, 24), 1);
  store_habit(READ, &habit);
}

static void back_from_a_cleared_first_day(void) {
  int32_t first = day_number(2025, 9, 24);
  go_to_month();
  hold(UP, FAR_BACK_MS);
  CHECK_STR(shown.month.title, "September 2025");
  press(SELECT);
  press_times(UP, 6);
  CHECK_STR(shown.month.title, "Wed 24 Sep 2025");
  CHECK_INT(stored_level(READ, first), 1);
  press_times(SELECT, 2);
  CHECK_INT(stored_level(READ, first), 0);
  CHECK_STR(shown.month.title, "Wed 24 Sep 2025");

  press(BACK);
  CHECK_INT(shown.view, MONTH);
  CHECK_STR(shown.month.title, "December 2025"); // the earliest that Up reaches now
  CHECK_STR(shown.month.summary, "Not started yet");
  CHECK(!shown.month.earlier);
}

// The clock.

static void new_day_in_the_list(void) {
  set_clock(december(19), 3, 59, 50);
  press(SELECT);
  CHECK_INT(stored_level(READ, december(18)), 2);
  int writes = s_writes;
  wait_ms(9900);
  CHECK_STR(shown.overview.today, "2026-12-18");
  wait_ms(100);
  CHECK_STR(shown.overview.today, "2026-12-19");
  CHECK_INT(shown.overview.habits[READ].level, 0);
  CHECK_INT(s_writes, writes);
  press(SELECT);
  CHECK_INT(stored_level(READ, december(19)), 1);
  CHECK_INT(stored_level(READ, december(18)), 2);
}

static void new_day_while_editing(void) {
  go_to_month();
  press(SELECT);
  int writes = s_writes;
  set_clock(december(19), 4, 0, 0);
  CHECK_STR(shown.month.title, "Yesterday, 18 Dec");
  CHECK_INT(s_writes, writes);
  press(SELECT);
  CHECK_INT(stored_level(READ, december(18)), 2);
  CHECK_INT(stored_level(READ, december(19)), 0);

  press(BACK);
  CHECK_STR(shown.month.title, "December");
  set_clock(day_number(2027, 1, 1), 4, 0, 0);
  CHECK_STR(shown.month.title, "December 2026");
}

static void clock_set_back(void) {
  go_to_month();
  set_clock(day_number(2026, 11, 10), 12, 0, 0);
  CHECK_STR(shown.month.title, "November");
  set_clock(december(18), 12, 0, 0);
  CHECK_STR(shown.month.title, "November");
  press(DOWN);
  CHECK_STR(shown.month.title, "December");
}

// From Monday, at four in the morning on Monday the 21st.
static void new_week_in_the_list(void) {
  send_list_days(LIST_THIS_WEEK);
  set_clock(december(21), 3, 59, 59);
  check_strip(6, "aaaaaaT"); // Sunday the 20th still
  wait_ms(1000);
  CHECK_STR(shown.overview.today, "2026-12-21");
  check_strip(0, "T......");
  press(SELECT);
  CHECK_INT(stored_level(READ, december(21)), 1);
}

// The tween is over at once: the rows are at rest.
static void new_week_during_a_move(void) {
  send_list_days(LIST_THIS_WEEK);
  set_clock(december(21), 3, 59, 59);
  wait_ms(860);
  press(DOWN); // 40 ms
  CHECK_INT(shown.list.rows[1].bottom - shown.list.rows[1].top < shown.metrics->selected_height, true);
  wait_ms(100);
  CHECK_INT(shown.row, 1);
  CHECK_INT(shown.list.rows[1].bottom - shown.list.rows[1].top, shown.metrics->selected_height);
  check_strip(0, "T......");
}

// From Monday, on Tuesday the 15th: the days after it have levels, and no circles.
static void clock_set_back_in_this_week(void) {
  send_name(7, "Swim"); // added on the 18th
  send_list_days(LIST_THIS_WEEK);
  check_strip(4, "aaaaT..");
  set_clock(december(15), 12, 0, 0);
  CHECK_INT(shown.overview.today_column, 1);
  check_strip(1, "aT.....");
  press_times(DOWN, shown.overview.count - 1);
  wait_ms(400);
  CHECK_STR(shown.overview.habits[shown.row].name, "Swim");
  check_strip(1, ".T....."); // today is a circle all the same
}

static void month_opens_from_this_week(void) {
  send_list_days(LIST_THIS_WEEK);
  hold(SELECT, 501);
  wait_ms(100);
  CHECK_INT(shown.view, OPENING);
  check_strip(4, "aaaaT..");
  wait_ms(1000);
  press(BACK);
  wait_ms(100);
  CHECK_INT(shown.view, OPENING); // closing
  check_strip(4, "aaaaT..");
}

// Settings messages.

static void message_with_the_month_open(void) {
  press(DOWN);
  go_to_month();
  press(UP);
  wait_ms(1000);
  add_number(MESSAGE_KEY_Format, TUPLE_INT, 4, 1);
  add_text(MESSAGE_KEY_Name + MEDITATE, "Sit");
  add_text(MESSAGE_KEY_Color + MEDITATE, "red");
  add_number(MESSAGE_KEY_MaxLevel + MEDITATE, TUPLE_INT, 4, 1);
  send_message();
  CHECK_INT(shown.view, MONTH);
  CHECK_STR(shown.month.title, "November");
  CHECK_INT(shown.row, 1);
  CHECK_STR(shown.overview.habits[1].name, "Sit");
  CHECK_STR(shown.overview.habits[1].color, "red");
  CHECK_INT(shown.overview.habits[1].max_level, 1);

  send_name(READ, "");
  CHECK_INT(shown.view, MONTH);
  CHECK_STR(shown.month.title, "November");
  CHECK_INT(shown.row, 0);
  CHECK_STR(shown.overview.habits[0].name, "Sit");

  send_name(MEDITATE, "");
  CHECK_INT(shown.view, LIST);
  CHECK_INT(shown.row, 0);
  CHECK_STR(shown.overview.habits[0].name, "Stretch");
  press(SELECT);
  CHECK_INT(stored_level(STRETCH, december(18)), 1);
}

// December 2026 starts on a Tuesday.
static void week_start_with_the_month_open(void) {
  go_to_month();
  CHECK_INT(shown.month.lead, 1);
  CHECK_STR(shown.month.letters[0], "M");
  send_week_start(WEEK_FROM_SUNDAY);
  CHECK_INT(shown.view, MONTH);
  CHECK_INT(shown.month.lead, 2);
  CHECK_STR(shown.month.letters[0], "S");
  CHECK_STR(shown.month.letters[1], "M");
  CHECK_INT(stored_week_start(), WEEK_FROM_SUNDAY);
  CHECK_STR(shown.notice, "");
  send_week_start(WEEK_FROM_SATURDAY);
  CHECK_INT(shown.month.lead, 3);
}

static void other_week_starts_change_nothing(void) {
  send_week_start(WEEK_FROM_SUNDAY);
  int writes = s_writes;
  const int others[] = {3, -1, 7};
  for (int i = 0; i < 3; i++) send_week_start(others[i]);
  add_number(MESSAGE_KEY_Format, TUPLE_INT, 4, 1); // without the key
  send_message();
  CHECK_INT(s_writes, writes);
  CHECK_INT(stored_week_start(), WEEK_FROM_SUNDAY);
  go_to_month();
  CHECK_INT(shown.month.lead, 2);
}

// The next save of anything writes it.
static void week_start_not_saved(void) {
  s_failing_write = KEY_HEADER;
  send_week_start(WEEK_FROM_SATURDAY);
  CHECK_STR(shown.notice, "Not saved");
  CHECK_INT(stored_week_start(), WEEK_FROM_MONDAY);
  s_failing_write = -1;
  press(SELECT);
  CHECK_INT(stored_week_start(), WEEK_FROM_SATURDAY);
}

// Friday the 18th: with weeks from Monday the 14th to the 17th stand before it, the weekend after it.
static void this_week_in_the_list(void) {
  check_strip(6, "aaaaaaT");
  send_list_days(LIST_THIS_WEEK);
  CHECK_INT(shown.view, LIST);
  check_strip(4, "aaaaT..");
  CHECK_INT(stored_list_days(), LIST_THIS_WEEK);
  CHECK_STR(shown.notice, "");
  send_week_start(WEEK_FROM_SATURDAY);
  check_strip(6, "aaaaaaT");
  send_week_start(WEEK_FROM_SUNDAY);
  check_strip(5, "aaaaaT.");
  press(DOWN);
  wait_ms(400);
  CHECK_INT(shown.row, 1);
  check_strip(5, "aaaaaT.");
  send_list_days(LIST_LAST_DAYS);
  check_strip(6, "aaaaaaT");
}

static void other_list_days_change_nothing(void) {
  send_list_days(LIST_THIS_WEEK);
  int writes = s_writes;
  const int others[] = {2, -1, 255, LIST_THIS_WEEK};
  for (int i = 0; i < 4; i++) send_list_days(others[i]);
  add_number(MESSAGE_KEY_Format, TUPLE_INT, 4, 1); // without the key
  send_message();
  CHECK_INT(s_writes, writes);
  CHECK_INT(stored_list_days(), LIST_THIS_WEEK);
  check_strip(4, "aaaaT..");
}

// The next save of anything writes it.
static void list_days_not_saved(void) {
  s_failing_write = KEY_HEADER;
  send_list_days(LIST_THIS_WEEK);
  CHECK_STR(shown.notice, "Not saved");
  CHECK_INT(stored_list_days(), LIST_LAST_DAYS);
  check_strip(4, "aaaaT..");
  s_failing_write = -1;
  press(SELECT);
  CHECK_INT(stored_list_days(), LIST_THIS_WEEK);
}

static void choose_this_week(void) {
  put_samples(december(18));
  Meta meta = {.header = HEADER_NONE, .list_days = LIST_THIS_WEEK};
  uint8_t bytes[META_BYTES];
  encode_meta(&meta, bytes);
  put(KEY_HEADER, bytes, sizeof(bytes));
}

static void this_week_after_a_restart(void) {
  CHECK(!shown.list.header_line.shown);
  check_strip(4, "aaaaT..");
}

// Another header shows at once, with the rows at their new places. One this app doesn't know changes nothing.
static void no_header_and_back(void) {
  const int below_the_dots = shown.list.rows[0].top;
  CHECK_INT(below_the_dots, BY_SHAPE(46, 30));
  send_header(1);
  CHECK(!shown.list.title && !shown.list.header_dots[0].shown && !shown.list.header_line.shown);
  const int top = shown.list.rows[0].top;
  CHECK(top < below_the_dots);
  CHECK_INT(s_keys[KEY_HEADER].bytes[1], HEADER_NONE);
  const int32_t unknown[] = {HEADER_VALUES, -1};
  for (int i = 0; i < 2; i++) {
    send_header(unknown[i]);
    CHECK_INT(s_keys[KEY_HEADER].bytes[1], HEADER_NONE);
    CHECK_INT(shown.list.rows[0].top, top);
  }
  send_header(0);
  CHECK_INT(s_keys[KEY_HEADER].bytes[1], HEADER_DOTS);
  CHECK(shown.list.header_dots[0].shown && shown.list.header_line.shown);
  CHECK_INT(shown.list.rows[0].top, below_the_dots);
}

// Without a header, from the first row to its month and back to that row.
static void month_from_a_high_row(void) {
  send_header(1);
  const int top = shown.list.rows[READ].top;
  CHECK(top < BY_SHAPE(46, 30));
  go_to_month();
  press(BACK);
  wait_ms(1000);
  CHECK_INT(shown.view, LIST);
  CHECK(shown.list.rows[READ].filled);
  CHECK_INT(shown.list.rows[READ].top, top);
}

// Each number that is read too wide takes in bytes of the field after it.
static void message_numbers(void) {
  add_number(MESSAGE_KEY_Format, TUPLE_UINT, 1, 1);
  for (int i = 0; i < SAMPLE_HABITS; i++) {
    if (i != JOURNAL) add_text(MESSAGE_KEY_Name + i, "A habit");
  }
  add_field(MESSAGE_KEY_Name + JOURNAL, TUPLE_CSTRING, "Diary", 5); // without its closing zero
  add_number(MESSAGE_KEY_MaxLevel + READ, TUPLE_INT, 1, -1);
  add_number(MESSAGE_KEY_MaxLevel + MEDITATE, TUPLE_INT, 2, 1);
  add_text(MESSAGE_KEY_MaxLevel + STRETCH, "1");
  add_number(MESSAGE_KEY_MaxLevel + NO_SOCIAL_MEDIA, TUPLE_UINT, 1, 200);
  add_number(MESSAGE_KEY_MaxLevel + WATER, TUPLE_UINT, 2, 40000);
  add_number(MESSAGE_KEY_Header, TUPLE_INT, 1, -1);
  send_message();
  const OverviewHabit *habits = shown.overview.habits;
  CHECK_INT(habits[READ].max_level, 1);
  CHECK_INT(habits[MEDITATE].max_level, 1);
  CHECK_INT(habits[STRETCH].max_level, 1);
  CHECK_STR(habits[JOURNAL].name, "Journal");
  CHECK_INT(habits[NO_SOCIAL_MEDIA].max_level, 2);
  CHECK_INT(habits[WATER].max_level, 2);
  CHECK_INT(s_keys[KEY_HEADER].bytes[1], HEADER_DOTS);
  CHECK(shown.list.header_line.shown);

  add_number(MESSAGE_KEY_Format, TUPLE_INT, 2, 1);
  add_text(MESSAGE_KEY_Name + READ, "Read");
  add_number(MESSAGE_KEY_MaxLevel + READ, TUPLE_UINT, 4, 0x10000);
  add_text(MESSAGE_KEY_Name + WATER, "Water");
  add_number(MESSAGE_KEY_MaxLevel + WATER, TUPLE_INT, 2, -1);
  add_number(MESSAGE_KEY_Header, TUPLE_UINT, 4, 1);
  send_message();
  CHECK_INT(shown.overview.habits[READ].max_level, 2);
  CHECK_INT(shown.overview.habits[WATER].max_level, 1);
  CHECK_INT(s_keys[KEY_HEADER].bytes[1], HEADER_NONE);
  CHECK(!shown.list.header_line.shown);
}

// Done with one step, then changed to two: still full, also when the message comes twice.
static void done_day_stays_full(void) {
  press_times(DOWN, WATER);
  press(SELECT); // today was done
  CHECK_INT(stored_level(WATER, december(18)), 0);
  press(SELECT);
  CHECK_INT(stored_level(WATER, december(18)), LEVEL_FULL);
  CHECK_INT(shown.overview.habits[WATER].level, 1);
  check_saved("180");
  for (int i = 0; i < 2; i++) {
    add_number(MESSAGE_KEY_Format, TUPLE_INT, 4, 1);
    add_text(MESSAGE_KEY_Name + WATER, "Water");
    add_number(MESSAGE_KEY_MaxLevel + WATER, TUPLE_INT, 4, 2);
    send_message();
    CHECK_INT(shown.overview.habits[WATER].max_level, 2);
    CHECK_INT(shown.overview.habits[WATER].level, 2);
    CHECK_INT(stored_level(WATER, december(18)), LEVEL_FULL);
  }
}

static void ignored_messages(void) {
  int writes = s_writes;
  add_text(MESSAGE_KEY_Name + READ, "Books");
  send_message();
  add_number(MESSAGE_KEY_Format, TUPLE_INT, 4, 2);
  add_text(MESSAGE_KEY_Name + READ, "Books");
  send_message();
  press(DOWN); // a frame of what the app has now
  CHECK_STR(shown.overview.habits[READ].name, "Read");
  CHECK_INT(s_writes, writes);
}

static void message_not_saved(void) {
  s_failing_write = KEY_HABITS + READ;
  send_name(READ, "Books");
  CHECK_STR(shown.overview.habits[READ].name, "Books");
  CHECK_STR(shown.notice, "Not saved");
  CHECK_INT(buzzed.started, 0);
}

// The habits are written, the header isn't.
static void header_not_saved(void) {
  s_failing_write = KEY_HEADER;
  add_number(MESSAGE_KEY_Format, TUPLE_INT, 4, 1);
  add_text(MESSAGE_KEY_Name + READ, "Books");
  add_number(MESSAGE_KEY_Header, TUPLE_INT, 4, 1);
  int writes = s_writes;
  send_message();
  CHECK_INT(s_writes, writes + 1);
  CHECK(!shown.list.header_line.shown);
  CHECK_STR(shown.notice, "Not saved");
  CHECK_INT(buzzed.started, 0);
}

// The second message changes nothing, so nothing in it is saved again: Read still isn't.
static void message_while_a_habit_waits(void) {
  select_unsaved_read();
  send_header(1);
  CHECK_INT(s_keys[KEY_HEADER].bytes[1], HEADER_NONE);
  CHECK_STR(shown.notice, "Not saved");
  wait_ms(3100);
  CHECK_STR(shown.notice, "");
  send_header(1);
  CHECK_STR(shown.notice, "Not saved");
}

// Every Select tries the delete again, and it keeps failing: only the message told it.
static void another_habit_is_saved_while_a_removal_waits(void) {
  s_failing_write = KEY_HABITS + STRETCH;
  send_name(STRETCH, "");
  CHECK_STR(shown.notice, "Not saved");
  wait_ms(3100);
  CHECK_STR(shown.notice, "");
  press(DOWN);
  press(SELECT);
  check_saved("60");
  CHECK_INT(stored_level(MEDITATE, december(18)), 1);
  press(SELECT);
  check_saved("180");
  CHECK_INT(stored_level(MEDITATE, december(18)), 2);
  CHECK_INT(stored_level(STRETCH, december(18)), 0);
}

// All ten habits, with the longest names and colours: 866 bytes.
static void largest_message(void) {
  char names[SLOTS][NAME_BYTES + 1];
  add_number(MESSAGE_KEY_Format, TUPLE_INT, 4, 1);
  for (int i = 0; i < SLOTS; i++) {
    snprintf(names[i], sizeof(names[i]), "%0*d", NAME_BYTES, i);
    add_text((uint32_t)(MESSAGE_KEY_Name + i), names[i]);
    add_text((uint32_t)(MESSAGE_KEY_Color + i), "purple");
    add_number((uint32_t)(MESSAGE_KEY_MaxLevel + i), TUPLE_INT, 4, 1 + i % 2);
  }
  add_number(MESSAGE_KEY_Header, TUPLE_INT, 4, 1);
  add_number(MESSAGE_KEY_WeekStart, TUPLE_INT, 4, WEEK_FROM_SUNDAY);
  add_number(MESSAGE_KEY_ListDays, TUPLE_INT, 4, LIST_THIS_WEEK);
  add_number(MESSAGE_KEY_TextSize, TUPLE_INT, 4, TEXT_LARGER);
  CHECK_INT(message_size(), 866);
  send_message();
  CHECK_INT(stored_week_start(), WEEK_FROM_SUNDAY);
  CHECK_INT(stored_list_days(), LIST_THIS_WEEK);
  CHECK_INT(stored_text_size(), TEXT_LARGER);
  CHECK_INT(shown.overview.count, SLOTS);
  for (int i = 0; i < SLOTS; i++) {
    CHECK_STR(shown.overview.habits[i].name, names[i]);
    CHECK_STR(shown.overview.habits[i].color, "purple");
    CHECK_INT(shown.overview.habits[i].max_level, 1 + i % 2);
  }
  CHECK(!shown.list.header_line.shown);
  press_times(DOWN, SLOTS - 1);
  press(SELECT);
  CHECK_INT(stored_level(SLOTS - 1, december(18)), 1);
}

// The phone reads the habits for a backup.

// An answer, and nothing else: the dots hop on, and only the next frame's timer draws.
static void backup_read_during_a_celebration(void) {
  fill_all_but_journal();
  press(SELECT);
  wait_ms(60);
  CHECK(shown.hopping);
  int frames = shown.frames, writes = s_writes;
  ask_backup(0);
  CHECK_INT(sent.count, 1);
  CHECK_INT(sent_number(MESSAGE_KEY_BackupStep), 1);
  CHECK_INT(sent_number(MESSAGE_KEY_BackupRun), 77);
  CHECK_INT(sent_number(MESSAGE_KEY_BackupAt), 0);
  CHECK_INT(sent_number(MESSAGE_KEY_BackupNext), 1);
  CHECK_INT(sent_number(MESSAGE_KEY_BackupResult), 1);
  CHECK(sent_field(MESSAGE_KEY_BackupState) != NULL);
  CHECK_INT(shown.frames, frames);
  CHECK_INT(s_writes, writes);
  CHECK_STR(shown.notice, "");
  wait_ms(40);
  CHECK(shown.hopping);
  CHECK_INT(sent.count, 1);
}

// Ten habits with the longest names: as many as fit, and no field is left out for lack of room.
static void backup_answer_fits(void) {
  largest_message();
  int count = 0;
  for (int32_t at = 1; at > 0; at = sent_number(MESSAGE_KEY_BackupNext)) {
    ask_backup(at);
    CHECK_INT(sent.count, ++count);
    CHECK(sent.size <= 636);
    const Tuple *data = sent_field(MESSAGE_KEY_BackupData);
    CHECK(data && data->type == TUPLE_BYTE_ARRAY && data->length > 0);
  }
  CHECK_INT(count, 4); // three habits of 154 bytes in each
  ask_backup(0); // the head has all ten names
  CHECK_INT(sent_field(MESSAGE_KEY_BackupData)->length, 550);
  CHECK_INT(sent.size, 624);
  ask_backup(-1);
  CHECK_INT(sent_number(MESSAGE_KEY_BackupResult), 3);
  CHECK(sent_field(MESSAGE_KEY_BackupData) == NULL);
}

// Records that don't fit aren't sent as if all is well.
static void backup_answer_too_large(void) {
  app_message_open(700, 400);
  ask_backup(1);
  CHECK(sent_field(MESSAGE_KEY_BackupData) == NULL);
  CHECK(sent_field(MESSAGE_KEY_BackupResult) == NULL);
  ask_backup(0);
  CHECK_INT(sent_number(MESSAGE_KEY_BackupResult), 1);
}

// No answer: the phone asks again.
static void backup_read_with_a_busy_outbox(void) {
  sent.busy = true;
  ask_backup(0);
  CHECK_INT(sent.count, 0);
  sent.busy = false;
  ask_backup(0);
  CHECK_INT(sent.count, 1);
}

// The phone puts a backup back.

// The list, on its first habit, and every button works there.
static void restored_from_an_open_month(void) {
  press(DOWN);
  go_to_month();
  CHECK_INT(shown.row, MEDITATE);
  restore_two();
  CHECK_INT(sent.count, 3);
  CHECK_INT(sent_number(MESSAGE_KEY_BackupStep), 4);
  CHECK_INT(sent_number(MESSAGE_KEY_BackupResult), 1);
  CHECK_INT(shown.view, LIST);
  CHECK_INT(shown.row, 0);
  CHECK_INT(shown.overview.count, 2);
  CHECK_STR(shown.overview.habits[0].name, "Swim");
  CHECK_STR(shown.overview.habits[1].name, "Row");
  CHECK_STR(shown.notice, "Backup restored");
  CHECK_INT(buzzed.started, 0);
  wait_ms(3100);
  CHECK_STR(shown.notice, "");

  press(DOWN);
  wait_ms(400);
  CHECK_INT(shown.row, 1);
  press(UP);
  wait_ms(400);
  CHECK_INT(shown.row, 0);
  press(SELECT);
  CHECK_INT(stored_level(SECOND_SIDE + STRETCH, december(18)), 2);
  CHECK_INT(stored_week_start(), WEEK_FROM_SUNDAY);
  CHECK_INT(stored_list_days(), LIST_THIS_WEEK);
  check_saved("180");
  go_to_month();
  CHECK_INT(shown.row, 0);
  press(BACK);
  wait_ms(1000);
  CHECK_INT(shown.view, LIST);
  press(BACK);
  CHECK(!app_open);
}

// Also when that habit is in the backup too.
static void restored_from_the_month_of_a_kept_slot(void) {
  press(DOWN);
  press(DOWN);
  go_to_month();
  CHECK_INT(shown.row, STRETCH);
  restore_two();
  CHECK_INT(shown.view, LIST);
  CHECK_INT(shown.row, 0);
}

static void restored_during_a_celebration(void) {
  fill_all_but_journal();
  press(SELECT);
  wait_ms(60);
  CHECK(shown.hopping);
  restore_two();
  CHECK(!shown.hopping);
  CHECK_INT(shown.overview.count, 2);
  CHECK_STR(shown.notice, "Backup restored");
  int frames = shown.frames;
  wait_ms(1000);
  CHECK_INT(shown.frames, frames);
}

static void restore_not_saved(void) {
  press(DOWN);
  go_to_month();
  s_failing_write = KEY_HEADER;
  restore_two();
  CHECK_INT(sent_number(MESSAGE_KEY_BackupResult), 4);
  CHECK_STR(shown.notice, "Not restored, try again");
  CHECK_INT(shown.view, MONTH);
  CHECK_INT(shown.row, MEDITATE);
  CHECK_INT(shown.overview.count, SAMPLE_HABITS);
  s_failing_write = -1;
  press(BACK);
  wait_ms(1000);
  CHECK_INT(shown.view, LIST);
  CHECK_INT(shown.row, MEDITATE);
  press(SELECT);
  CHECK(stored_level(MEDITATE, december(18)) >= 0);
  CHECK_INT(s_keys[KEY_HEADER].bytes[2], 0);
}

// What the load has to tell goes before the good news.
static void restored_with_a_damaged_habit(void) {
  s_failing_read = KEY_HABITS + SECOND_SIDE + WATER;
  restore_two();
  CHECK_INT(shown.overview.count, 1);
  CHECK_STR(shown.notice, "1 habit can't be read");
}

static void restored_but_not_loaded(void) {
  s_missed = KEY_HEADER;
  restore_two();
  CHECK_INT(sent_number(MESSAGE_KEY_BackupResult), 1);
  CHECK_STR(shown.notice, "Close and reopen the app");
  CHECK_INT(shown.overview.count, 0);
  ask_backup(0); // it doesn't know which slots have a habit, so the settings page mustn't offer any
  CHECK_INT(sent_number(MESSAGE_KEY_BackupResult), 3);
  CHECK(sent_field(MESSAGE_KEY_BackupData) == NULL);
  s_missed = -1;
  int writes = s_writes;
  press(SELECT);
  send_name(READ, "Books");
  CHECK_STR(shown.notice, "Not saved");
  CHECK_INT(s_writes, writes);
}

static void restored_and_closed(void) {
  restore_two();
  press(SELECT);
  press(DOWN);
  press(SELECT);
  press(BACK);
  CHECK(!app_open);
}

static void menu_has_the_backups_count(void) {
  CHECK_INT(app_menu.updates, 1);
  CHECK_INT(app_menu.count, 2);
  CHECK_STR(app_menu.texts[0].text, "2 of 2");
  CHECK_STR(app_menu.texts[1].text, "0 of 2");
}

// The phone drops one that is too old, which the watch can have forgotten.
static void restore_given_up(void) {
  int writes = s_writes;
  send_import(5, 0, NULL, 0);
  CHECK_INT(sent_number(MESSAGE_KEY_BackupResult), 1);
  CHECK_STR(shown.notice, "Not restored, try again");
  CHECK_INT(shown.overview.count, SAMPLE_HABITS);
  CHECK_INT(s_writes, writes);
  wait_ms(3100);
  CHECK_STR(shown.notice, "");
}

static void restore_goes_quiet(void) {
  send_import(2, 0, NULL, 0);
  wait_ms(QUIET_MS - 1000);
  send_import(2, 0, NULL, 0); // the same again: the wait starts again too
  wait_ms(QUIET_MS - 1000);
  ask_backup(0); // so does it after a question
  wait_ms(QUIET_MS - 100);
  CHECK_STR(shown.notice, "");
  wait_ms(200);
  CHECK_STR(shown.notice, INTERRUPTED);
  CHECK_INT(shown.overview.count, SAMPLE_HABITS);
  wait_ms(3000);
  CHECK_STR(shown.notice, "");
  wait_ms(2 * QUIET_MS); // told once
  CHECK_STR(shown.notice, "");
  restore_two(); // the phone goes on after all
  CHECK_STR(shown.notice, "Backup restored");
}

// Not saved, refused, given up or done.
static void restore_that_ends_leaves_no_timer(void) {
  for (int end = 0; end < 4; end++) {
    if (end == 1 || end == 2) {
      send_import(2, 0, NULL, 0);
      send_import(end == 1 ? 3 : 5, 0, NULL, 0); // a part without data is refused
    } else {
      s_failing_write = end == 0 ? KEY_HEADER : -1;
      restore_two();
    }
    CHECK_STR(shown.notice, end == 3 ? "Backup restored" : "Not restored, try again");
    s_failing_write = -1;
    wait_ms(3100);
    int frames = shown.frames;
    wait_ms(2 * QUIET_MS);
    CHECK_STR(shown.notice, "");
    CHECK_INT(shown.frames, frames);
  }
  ask_backup(0); // nor does a backup that is only read start one
  int frames = shown.frames;
  wait_ms(2 * QUIET_MS);
  CHECK_INT(shown.frames, frames);
}

static void restore_goes_quiet_in_a_month(void) {
  go_to_month();
  send_import(2, 0, NULL, 0);
  wait_ms(QUIET_MS + 100);
  CHECK_INT(shown.view, MONTH);
  CHECK_STR(shown.notice, INTERRUPTED);
}

// Start and close.

static void nothing_stored(void) {}

static void first_start(void) {
  CHECK_INT(s_writes, 1);
  CHECK_INT(s_written[0], KEY_HEADER);
  CHECK_INT(shown.view, LIST);
  CHECK_INT(shown.overview.count, 0);
  CHECK(!shown.overview.unreadable);
  CHECK_STR(shown.notice, "");
}

static void unwritable_header(void) {
  s_failing_write = KEY_HEADER;
}

static void first_start_without_header(void) {
  CHECK_INT(shown.overview.count, 0);
  CHECK_STR(shown.notice, "Not saved");
  CHECK_INT(buzzed.started, 0);
  wait_ms(3000);
  CHECK_STR(shown.notice, "");
}

// Added at the first start: from that day, with nothing done.
static void first_habit(void) {
  send_name(READ, "Run");
  CHECK_INT(shown.overview.count, 1);
  CHECK_STR(shown.overview.habits[0].name, "Run");
  CHECK_STR(shown.overview.habits[0].color, "purple");
  CHECK_INT(shown.overview.habits[0].streak, 0);
  for (int k = 0; k < ROW_TODAY; k++) CHECK_INT(shown.overview.habits[0].levels[k], DAY_BEFORE);
  CHECK_INT(stored_level(READ, december(18)), 0);
  press(SELECT);
  check_saved("180");
  CHECK_INT(stored_level(READ, december(18)), LEVEL_FULL);
}

static void last_habit_removed(void) {
  CHECK_INT(shown.overview.count, 1);
  send_name(READ, "");
  CHECK_INT(shown.view, LIST);
  CHECK_INT(shown.overview.count, 0);
  CHECK(!shown.overview.unreadable);
}

static void last_habit_is_gone(void) {
  for (int key = KEY_HABITS; key < KEYS; key++) CHECK_INT(s_keys[key].size, 0);
  CHECK_INT(s_keys[KEY_HEADER].size, META_BYTES);
  menu_has_no_text();
}

static void after_the_last_habit(void) {
  put_samples(december(18));
  for (int i = 0; i < SAMPLE_HABITS; i++) s_keys[KEY_HABITS + i].size = 0;
}

static void empty_after_a_restart(void) {
  CHECK_INT(shown.view, LIST);
  CHECK_INT(shown.overview.count, 0);
  CHECK_STR(shown.notice, "");
  CHECK_INT(s_writes, 0);
}

static void only_an_unreadable_habit(void) {
  put(KEY_HABITS + READ, "?", 1);
}

// It doesn't look like a new watch, also once the notice is gone.
static void nothing_but_unreadable(void) {
  CHECK_INT(shown.overview.count, 0);
  CHECK_STR(shown.notice, "1 habit can't be read");
  wait_ms(3000);
  CHECK_STR(shown.notice, "");
  CHECK(shown.overview.unreadable);
  CHECK_INT(s_keys[KEY_HABITS + READ].size, 1);
}

// The settings record is gone too, so nothing else tells that the watch isn't new.
static void habit_missed_at_the_start(void) {
  put_samples(december(18));
  s_keys[KEY_HEADER].size = 0;
  for (int i = 1; i < SAMPLE_HABITS; i++) s_keys[KEY_HABITS + i].size = 0;
  s_missed = KEY_HABITS + READ;
  s_misses = 1;
}

static void one_damaged_record(void) {
  put_samples(december(18));
  put(KEY_HABITS + READ, "?", 1);
}

static void one_unreadable_habit(void) {
  CHECK_STR(shown.notice, "1 habit can't be read");
  CHECK_INT(shown.overview.count, SAMPLE_HABITS - 1);
  wait_ms(2900);
  CHECK_STR(shown.notice, "1 habit can't be read");
  wait_ms(100);
  CHECK_STR(shown.notice, "");
}

static void two_damaged_records(void) {
  one_damaged_record();
  put(KEY_HABITS + WATER, "?", 1);
}

static void two_unreadable_habits(void) {
  CHECK_STR(shown.notice, "2 habits can't be read");
  CHECK_INT(shown.overview.count, SAMPLE_HABITS - 2);
  wait_ms(3000);
  CHECK_STR(shown.notice, "");
}

static void unreadable_storage(void) {
  put_samples(december(18));
  s_unopened = true;
}

static void error_screen_only(void) {
  CHECK_INT(shown.view, STORAGE_ERROR);
  CHECK_INT(s_writes, 0);
  CHECK(!touch_listened);
  menu_has_no_text();
}

// The watch's text size.

static void text_size_smallest(void) {
  put_samples(december(18));
  text_size = PreferredContentSizeSmall;
}

static void text_size_smaller(void) {
  put_samples(december(18));
  text_size = PreferredContentSizeMedium;
}

static void text_size_larger(void) {
  put_samples(december(18));
  text_size = PreferredContentSizeExtraLarge;
}

static void unreadable_and_smaller(void) {
  unreadable_storage();
  text_size = PreferredContentSizeMedium;
}

static void unreadable_and_larger(void) {
  unreadable_storage();
  text_size = PreferredContentSizeExtraLarge;
}

// Only which sizes the screen gets: storage_error.c, which draws it, isn't part of this test.
static void check_error_screen(const Metrics *metrics, int line) {
  CHECK_INT(shown.view, STORAGE_ERROR);
  CHECK(shown.metrics == metrics);
  CHECK_INT(shown.metrics->line_size, line);
}

static void smaller_error_screen(void) {
  check_error_screen(&METRICS_SMALLER, 18);
}

static void regular_error_screen(void) {
  check_error_screen(&METRICS_REGULAR, 24);
}

// Its lines don't fit at the names' 28 px.
static void larger_error_screen(void) {
  check_error_screen(&METRICS_LARGER, 24);
}

static void check_sizes(const Metrics *metrics, int name, int small, int closed, int selected) {
  CHECK(shown.metrics == metrics);
  CHECK_INT(shown.metrics->name_size, name);
  CHECK_INT(shown.metrics->small_size, small);
  CHECK_INT(shown.list.rows[0].bottom - shown.list.rows[0].top, selected);
  CHECK_INT(shown.list.rows[1].bottom - shown.list.rows[1].top, closed);
}

static void sizes_are_smaller(void) {
  check_sizes(&METRICS_SMALLER, 18, 14, BY_SHAPE(28, 23), BY_SHAPE(66, 60));
}

static void sizes_are_regular(void) {
  check_sizes(&METRICS_REGULAR, 24, 18, BY_SHAPE(32, 28), BY_SHAPE(72, 66));
}

static void sizes_are_larger(void) {
  check_sizes(&METRICS_LARGER, 28, 18, BY_SHAPE(38, 33), BY_SHAPE(82, 76));
  hold(SELECT, 600);
  wait_ms(400);
  CHECK_INT(shown.view, MONTH);
}

// It counts from the next start.
static void text_size_changes_while_open(void) {
  text_size = PreferredContentSizeExtraLarge;
  press(DOWN);
  wait_ms(400);
  press(UP);
  wait_ms(400);
  sizes_are_regular();
  send_list_days(LIST_THIS_WEEK);
  sizes_are_regular();
}

// The text size chosen on the settings page.

static void smaller_text_chosen(void) {
  sizes_are_regular();
  int writes = s_writes;
  send_text_size(TEXT_SMALLER);
  sizes_are_smaller();
  CHECK_INT(stored_text_size(), TEXT_SMALLER);
  CHECK_INT(s_writes, writes + 1);
  CHECK_STR(shown.notice, "");
  send_text_size(TEXT_REGULAR);
  sizes_are_regular();
}

static void store_text_size(int choice) {
  put_samples(december(18));
  uint8_t bytes[META_BYTES];
  encode_meta(&(Meta){.header = HEADER_DOTS, .text_size = (uint8_t)choice}, bytes);
  put(KEY_HEADER, bytes, sizeof(bytes));
}

static void smaller_text_chosen_before(void) {
  store_text_size(TEXT_SMALLER);
}

static void larger_text_chosen_in_the_month(void) {
  go_to_month();
  send_text_size(TEXT_LARGER);
  CHECK_INT(shown.view, MONTH);
  CHECK_STR(shown.month.title, "December");
  CHECK(shown.metrics == &METRICS_LARGER);
  press(BACK);
  wait_ms(1000);
  CHECK_INT(shown.view, LIST);
  sizes_are_larger();
}

static void larger_text_restarted_at_smaller(void) {
  store_text_size(TEXT_LARGER);
  text_size = PreferredContentSizeMedium;
}

static void smaller_text_on_a_larger_watch(void) {
  send_text_size(TEXT_SMALLER);
  sizes_are_smaller();
  send_text_size(TEXT_AUTO);
  CHECK_INT(stored_text_size(), TEXT_AUTO);
  sizes_are_larger();
}

static void other_text_sizes_change_nothing(void) {
  send_text_size(TEXT_SMALLER);
  int writes = s_writes;
  const int others[] = {TEXT_VALUES, -1, 255, TEXT_SMALLER};
  for (int i = 0; i < 4; i++) send_text_size(others[i]);
  add_number(MESSAGE_KEY_Format, TUPLE_INT, 4, 1); // without the key
  send_message();
  CHECK_INT(s_writes, writes);
  CHECK_INT(stored_text_size(), TEXT_SMALLER);
  sizes_are_smaller();
}

// The next save of anything writes it.
static void text_size_not_saved(void) {
  s_failing_write = KEY_HEADER;
  send_text_size(TEXT_SMALLER);
  sizes_are_smaller();
  CHECK_STR(shown.notice, "Not saved");
  CHECK_INT(stored_text_size(), TEXT_AUTO);
  s_failing_write = -1;
  press(SELECT);
  CHECK_INT(stored_text_size(), TEXT_SMALLER);
}

static void restored_text_size(void) {
  sizes_are_smaller();
  restore_two();
  CHECK_STR(shown.notice, "Backup restored");
  CHECK_INT(stored_text_size(), TEXT_LARGER);
  CHECK_INT(shown.view, LIST);
  sizes_are_larger();
}

static void unreadable_with_a_choice(void) {
  store_text_size(TEXT_SMALLER);
  s_unopened = true;
}

static void select_and_close(void) {
  press(SELECT);
  press(BACK);
  CHECK(!app_open);
}

static void menu_has_the_count(void) {
  CHECK_INT(app_menu.updates, 1);
  CHECK_INT(app_menu.count, 2);
  CHECK_STR(app_menu.texts[0].text, "3 of 6");
  CHECK_INT(app_menu.texts[0].expires, december(19) * 86400L + 4 * 3600 - UTC_OFFSET_S);
  CHECK_STR(app_menu.texts[1].text, "0 of 6");
  CHECK_INT(app_menu.texts[1].expires, 0);
}

static void select_unsaved_and_close(void) {
  s_failing_write = KEY_HABITS + READ;
  select_and_close();
}

// An update without texts also takes away an earlier run's.
static void menu_has_no_text(void) {
  CHECK_INT(app_menu.updates, 1);
  CHECK_INT(app_menu.count, 0);
}

// What the tests share.

static int32_t december(int day) {
  return day_number(2026, 12, day);
}

// As a next start reads it; -1 without a record.
static int stored_level(int slot, int32_t day) {
  Habit habit;
  int key = KEY_HABITS + slot;
  if (!decode_habit(&habit, s_keys[key].bytes, s_keys[key].size)) return -1;
  return habit_level(&habit, day);
}

// The same for the week start.
static int stored_week_start(void) {
  Meta meta;
  if (!decode_meta(&meta, s_keys[KEY_HEADER].bytes, s_keys[KEY_HEADER].size)) return -1;
  return meta.week_start;
}

// The same for the list's days.
static int stored_list_days(void) {
  Meta meta;
  if (!decode_meta(&meta, s_keys[KEY_HEADER].bytes, s_keys[KEY_HEADER].size)) return -1;
  return meta.list_days;
}

// The same for the text size.
static int stored_text_size(void) {
  Meta meta;
  if (!decode_meta(&meta, s_keys[KEY_HEADER].bytes, s_keys[KEY_HEADER].size)) return -1;
  return meta.text_size;
}

static void store_habit(int slot, const Habit *habit) {
  uint8_t bytes[HABIT_BYTES_MAX], header[META_BYTES];
  put((uint32_t)(KEY_HABITS + slot), bytes, encode_habit(habit, bytes));
  encode_meta(&(Meta){.header = HEADER_DOTS}, header);
  put(KEY_HEADER, header, sizeof(header));
}

// The middle of a row in the last frame.
static int row_y(int row) {
  const RowFrame *r = &shown.list.rows[row];
  CHECK(r->shown);
  return (r->top + r->bottom) / 2;
}

static void tap_row(int row) {
  tap(CENTER_X, row_y(row));
}

static void hold_at(int x, int y, uint32_t ms) {
  touch_down(x, y);
  wait_ms(ms);
  touch_up();
}

static Seen seen_now(void) {
  return (Seen){.frames = shown.frames, .writes = s_writes, .buzzes = buzzed.started};
}

static void check_nothing_since(Seen seen) {
  CHECK_INT(shown.frames, seen.frames);
  check_nothing_saved_since(seen);
}

static void check_nothing_saved_since(Seen seen) {
  CHECK_INT(s_writes, seen.writes);
  CHECK_INT(buzzed.started, seen.buzzes);
}

// From the middle of the screen, in 10 steps.
static void swipe(int across, int up_down, uint32_t ms) {
  touch_down(CENTER_X, CENTER_Y);
  for (int i = 1; i <= 10; i++) {
    wait_ms(ms / 10);
    touch_move(CENTER_X + across * i / 10, CENTER_Y + up_down * i / 10);
  }
  touch_up();
}

static void ten_habits(void) {
  static const char *const NAMES[] = {"Floss", "Walk", "Piano", "Sleep"};
  for (int i = 0; i < 4; i++) send_name(WATER + 1 + i, NAMES[i]);
  CHECK_INT(shown.overview.count, SLOTS);
}

// Where the first row stands, from one near the middle: a row that comes into view goes faster.
static int first_top(void) {
  CHECK_INT(shown.row, READ);
  for (int i = SLOTS - 1; i > 0; i--) {
    const RowFrame *row = &shown.list.rows[i];
    if (!row->shown || row->bottom > 170) continue;
    const Metrics *metrics = shown.metrics;
    return row->top - i * (metrics->row_height + ROW_GAP) - (metrics->selected_height - metrics->row_height);
  }
  return SCREEN_HEIGHT;
}

// 60 px at `speed` px/s, below 0 is up, and off the screen without a stop.
static void flick(int speed) {
  int step = speed / 100, moved = 0;
  touch_down(CENTER_X, CENTER_Y);
  while (abs(moved) < 60) {
    wait_ms(10);
    moved += step;
    touch_move(CENTER_X, CENTER_Y + moved);
  }
  touch_up();
}

static void scroll_to_end(void) {
  swipe(0, -200, 500);
  wait_ms(500);
}

// To the end, with `row` selected: Read, out of view, or one that shows.
static void check_scrolled(int row) {
  CHECK_INT(shown.view, LIST);
  CHECK_INT(shown.row, row);
  CHECK(!shown.list.rows[READ].shown);
  CHECK_INT(shown.list.rows[MEDITATE].top, BY_SHAPE(46, 30));
  CHECK_INT(shown.list.rows[WATER].bottom, row == READ ? BY_SHAPE(222, 178) : BY_SHAPE(226, 216));
}

static void check_list_rests_on(int row) {
  Layout layout = layout_at_rest(shown.overview.count, row, HEADER_DOTS, shown.metrics);
  Frame frame;
  layout_frame(&frame, &layout, &layout, PROGRESS_ONE, HEADER_DOTS, shown.overview.today_column);
  CHECK_INT(shown.view, LIST);
  CHECK_INT(shown.row, row);
  for (int i = 0; i < frame.count; i++) CHECK_INT(shown.list.rows[i].top, frame.rows[i].top);
  CHECK_INT(shown.list.header_line.left, frame.header_line.left);
}

// Whatever a touch would still become after `interrupt`, which gives the row that is then selected, it
// does nothing; the next one works.
static void check_ends_touch(int (*interrupt)(void)) {
  for (int rest = 0; rest < 4; rest++) { // a long press, a tap, a swipe up and one to the right
    touch_down(CENTER_X, row_y(shown.row == 0 ? 1 : 0));
    wait_ms(rest == 1 ? 50 : 200);
    int selected = interrupt();
    int writes = s_writes, buzzes = buzzed.started;
    if (rest == 0) wait_ms(700);
    if (rest == 2) touch_move(CENTER_X, CENTER_Y - 100);
    if (rest == 3) touch_move(CENTER_X + 60, CENTER_Y);
    wait_ms(30);
    touch_up();
    wait_ms(1000);
    CHECK(app_open);
    CHECK_INT(shown.view, LIST);
    CHECK_INT(shown.row, selected);
    CHECK_INT(s_writes, writes);
    CHECK_INT(buzzed.started, buzzes);
  }
  int other = shown.row == 0 ? 1 : 0;
  tap_row(other);
  wait_ms(1000);
  CHECK_INT(shown.row, other);
}

static void press_times(ButtonId button, int times) {
  for (int i = 0; i < times; i++) press(button);
}

// The selected habit's, from the list.
static void go_to_month(void) {
  hold(SELECT, 600);
  wait_ms(1000);
  CHECK_INT(shown.view, MONTH);
  CHECK_STR(shown.month.title, "December");
}

// Leaves Journal selected at level 1, with nothing moving: the next Select fills the day.
static void fill_all_but_journal(void) {
  press(SELECT);
  press(DOWN);
  press_times(SELECT, 2);
  press(DOWN);
  press_times(SELECT, 2);
  press(DOWN);
  press(SELECT);
  wait_ms(60);
  CHECK(!shown.hopping);
  wait_ms(1440);
}

// A name for one slot; an empty one removes its habit.
static void send_name(int slot, const char *name) {
  add_number(MESSAGE_KEY_Format, TUPLE_INT, 4, 1);
  add_text((uint32_t)(MESSAGE_KEY_Name + slot), name);
  send_message();
}

static void ask_backup(int32_t at) {
  add_number(MESSAGE_KEY_BackupStep, TUPLE_INT, 4, 1);
  add_number(MESSAGE_KEY_BackupRun, TUPLE_INT, 4, 77);
  add_number(MESSAGE_KEY_BackupAt, TUPLE_INT, 4, at);
  send_message();
}

// A whole import: Swim in slot 2 and Row in slot 5, both at the first of two levels today.
static void restore_two(void) {
  static const char *const names[] = {"Swim", "Row"};
  const int slots[] = {STRETCH, WATER};
  uint8_t data[2 * (3 + HABIT_BYTES_MAX)];
  int size = 0;
  for (int i = 0; i < 2; i++) {
    Habit habit;
    store_default_habit(&habit, 1, december(1));
    strcpy(habit.name, names[i]);
    habit.max_level = 2;
    habit_set_level(&habit, december(18), 1);
    int bytes = encode_habit(&habit, data + size + 3);
    data[size] = 1;
    data[size + 1] = (uint8_t)slots[i];
    data[size + 2] = (uint8_t)bytes;
    size += 3 + bytes;
  }
  send_import(2, 0, NULL, 0);
  send_import(3, 0, data, size);
  send_import(4, 1, (const uint8_t[]){HEADER_DOTS, 1 << STRETCH | 1 << WATER, 0, 2, 0, WEEK_FROM_SUNDAY,
                                  LIST_THIS_WEEK, TEXT_LARGER}, 8);
}

static void send_import(int step, int32_t at, const void *data, int size) {
  add_number(MESSAGE_KEY_BackupStep, TUPLE_INT, 4, step);
  add_number(MESSAGE_KEY_BackupRun, TUPLE_INT, 4, s_import_run);
  add_number(MESSAGE_KEY_BackupAt, TUPLE_INT, 4, at);
  if (size > 0) add_field(MESSAGE_KEY_BackupData, TUPLE_BYTE_ARRAY, data, (size_t)size);
  send_message();
}

static int32_t sent_number(uint32_t key) {
  const Tuple *field = sent_field(key);
  CHECK(field && field->type == TUPLE_INT && field->length == 4);
  return field ? field->value->int32 : 0;
}

static void send_week_start(int week_start) {
  add_number(MESSAGE_KEY_Format, TUPLE_INT, 4, 1);
  add_number(MESSAGE_KEY_WeekStart, TUPLE_INT, 4, week_start);
  send_message();
}

static void send_list_days(int list_days) {
  add_number(MESSAGE_KEY_Format, TUPLE_INT, 4, 1);
  add_number(MESSAGE_KEY_ListDays, TUPLE_INT, 4, list_days);
  send_message();
}

static void send_text_size(int choice) {
  add_number(MESSAGE_KEY_Format, TUPLE_INT, 4, 1);
  add_number(MESSAGE_KEY_TextSize, TUPLE_INT, 4, choice);
  send_message();
}

// The selected row at rest: today's column, and a letter per column: T a circle for today, a one for
// another day, . a speck.
static void check_strip(int today_column, const char *sizes) {
  const RowFrame *row = &shown.list.rows[shown.row];
  char seen[WEEK_DAYS + 1] = "";
  for (int k = 0; k < ROW_DAYS; k++) {
    const Marker *m = &row->markers[k];
    if (!m->shown) continue;
    CHECK(m->letter);
    CHECK_INT(m->left, (strip_center_x2((int)strlen(seen)) - m->size) / 2);
    if (k == ROW_TODAY) CHECK_INT(strlen(seen), today_column);
    strcat(seen, m->size == DOT_TODAY ? "T" : m->size == DOT_PAST ? "a" : ".");
  }
  CHECK_STR(seen, sizes);
}

static void send_header(int32_t header) {
  add_number(MESSAGE_KEY_Format, TUPLE_INT, 4, 1);
  add_number(MESSAGE_KEY_Header, TUPLE_INT, 4, header);
  send_message();
}

// Read stays unsaved, and its notice is gone.
static void select_unsaved_read(void) {
  s_failing_write = KEY_HABITS + READ;
  press(SELECT);
  check_not_saved("Not saved", 1);
  wait_ms(3100);
  CHECK_STR(shown.notice, "");
}

// The last buzz tells the level, and there is no notice.
static void check_saved(const char *buzz) {
  CHECK_STR(buzzed.pattern, buzz);
  CHECK_STR(shown.notice, "");
}

// Told on the screen and felt, as the app's `buzzes`th buzz.
static void check_not_saved(const char *notice, int buzzes) {
  CHECK_STR(shown.notice, notice);
  CHECK_INT(buzzed.started, buzzes);
  CHECK_STR(buzzed.pattern, THREE_BUZZES);
}

int writes_done(void) {
  return s_writes;
}

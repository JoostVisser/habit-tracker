// What the watch answers when the phone reads its habits for a backup: from the storage (fakes), a
// message at a time. The messages are in docs/architecture.md, Backup.
#include "backup.h"

#include <pebble.h>

#include "build/host/backup_records.h"
#include "check.h"
#include "persist_store.h"
#include "storage.h"

#define TODAY 20805       // Friday 18 December 2026; its window starts on 2025-12-19
#define FIRST_DAY 20441   // that day
#define BLOCK_54 19872    // 2024-05-29 to 2025-05-31
#define KEY_READ_BLOCKS 20000
#define LONG 3 // the slot of the habit with a history

typedef struct {
  int kind;
  int slot;
  int size;
  const uint8_t *bytes;
} Record;

static BackupAnswer s_answer;
static BackupEvent s_event;
static Store s_store;

static void check_shared_records(void);
static void check_head(void);
static void check_sample_habits(void);
static void check_blocks_after_their_habit(void);
static void check_damaged_block(void);
static void check_damaged_habit(void);
static void check_missed_habit(void);
static void check_failed_removal(void);
static void check_unsaved_shown(void);
static void check_day_leaves_between_messages(void);
static void check_state(void);
static void check_unsaved(void);
static void check_unsaved_on_the_way(void);
static void check_refused(void);
static void check_no_habits(void);
static void check_export_restored(void);
static void check_parts_in_order(void);
static void check_import_refused(void);
static void check_end_twice(void);
static void check_restarted_import(void);
static void check_import_not_saved(void);
static void check_given_up(void);

static void tell(BackupStep step, int32_t run, int32_t at, const void *data, int size);
static void check_answer(int result, int32_t next, BackupEvent event);
static int add_habit(uint8_t *data, int size, int slot, const char *name);
static int add_block(uint8_t *data, int size, int slot, int block);
static void end_import(int32_t run, int32_t at, uint16_t slots, int records);
static void check_old_habits(int text_size);
static void ask(int32_t step, int32_t at);
static Record record(int index);
static int count_records(void);
static void check_record(int index, int kind, int slot);
static void check_shown(int index, int slot, const char *name);
static void check_block(int index, int kind, int block);
static void start(void);
static void add_long_habit(int slot, bool in_54);
static void set_level(int slot, int32_t day, int level);
static void settings(int slot, const char *name, const char *color);
static void choose_week_start(int week_start);
static void choose_list_days(int list_days);
static void choose_text_size(int text_size);

time_t fake_time(time_t *tloc) {
  (void)tloc; // persist_store.c passes none
  return 1797580800;
}

int main(void) {
  check_shared_records();
  check_head();
  check_sample_habits();
  check_blocks_after_their_habit();
  check_damaged_block();
  check_damaged_habit();
  check_missed_habit();
  check_failed_removal();
  check_unsaved_shown();
  check_day_leaves_between_messages();
  check_state();
  check_unsaved();
  check_unsaved_on_the_way();
  check_refused();
  check_no_habits();
  check_export_restored();
  check_parts_in_order();
  check_import_refused();
  check_end_twice();
  check_restarted_import();
  check_import_not_saved();
  check_given_up();
  return checks_done("backup");
}

// The bytes that the phone's test reads as well: habits, an older block and the head.
static void check_shared_records(void) {
  empty_storage();
  put(3, (const uint8_t[]){3, HEADER_NONE, 0, 0, 0, 0, 0, WEEK_FROM_SUNDAY, LIST_THIS_WEEK,
                         TEXT_LARGER}, META_BYTES);
  for (int i = 0; i < STORED_HABIT_COUNT; i++) {
    const StoredHabit *stored = &STORED_HABITS[i];
    Habit habit = {.color = color_index(stored->color), .max_level = (uint8_t)stored->max_level,
                   .anchor = stored->anchor, .start = stored->start,
                   .carry = (uint16_t)stored->carry,
                   .longest_before = (uint16_t)stored->longest_before};
    strcpy(habit.name, stored->name);
    for (int k = 0; k < stored->day_count; k++) {
      ring_set_level(habit.days, stored->days[k].day, stored->days[k].level);
    }
    uint8_t bytes[HABIT_BYTES_MAX];
    CHECK_INT(encode_habit(&habit, bytes), stored->size);
    CHECK(memcmp(bytes, stored->record, (size_t)stored->size) == 0);
    put(40 + (uint32_t)stored->slot, bytes, stored->size);
  }
  uint8_t block[ARCHIVE_BYTES];
  encode_archive(STORED_BLOCK_DAYS, block);
  put(STORED_BLOCK_KEY, block, sizeof(block));
  CHECK_INT(persist_load(&s_store), LOADED);

  ask(BACKUP_READ, 0);
  CHECK_INT(s_answer.size, sizeof(HEAD_ANSWER));
  CHECK(memcmp(s_answer.data, HEAD_ANSWER, sizeof(HEAD_ANSWER)) == 0);
  ask(BACKUP_READ, 1);
  CHECK_INT(s_answer.size, sizeof(RECORDS_ANSWER));
  CHECK(memcmp(s_answer.data, RECORDS_ANSWER, sizeof(RECORDS_ANSWER)) == 0);
  CHECK_INT(s_answer.next, BACKUP_NO_NEXT);
}

static void check_head(void) {
  start();
  settings(-1, NULL, NULL);
  ask(BACKUP_READ, 0);
  CHECK_INT(s_answer.result, BACKUP_OK);
  CHECK_INT(s_answer.request.step, BACKUP_READ);
  CHECK_INT(s_answer.request.run, 77);
  CHECK_INT(s_answer.request.at, 0);
  CHECK_INT(s_answer.next, 1);
  const uint8_t head[] = {2, HEADER_NONE, TODAY & 0xff, TODAY >> 8, 0x3f, 0, 0, 0,
                          0x00, 0xe8, 0x24, 0x6b, // the id: the time of the first start
                          0, WEEK_FROM_MONDAY, LIST_LAST_DAYS, TEXT_AUTO,
                          HEADER_NONE, WEEK_FROM_MONDAY, LIST_LAST_DAYS, TEXT_AUTO};
  CHECK(memcmp(s_answer.data, head, sizeof(head)) == 0);
  CHECK_INT(count_records(), SAMPLE_HABITS);
  for (int i = 0; i < SAMPLE_HABITS; i++) {
    check_shown(i, i, SAMPLES[i].name);
    CHECK_INT(record(i).bytes[0], color_index(SAMPLES[i].color));
    CHECK_INT(record(i).bytes[1], SAMPLES[i].max_level);
  }
}

// Six records of 110 to 121 bytes: the fifth doesn't fit with the first four.
static void check_sample_habits(void) {
  start();
  ask(BACKUP_READ, 1);
  CHECK_INT(count_records(), 4);
  for (int i = 0; i < 4; i++) check_record(i, RECORD_HABIT, i);
  uint8_t bytes[HABIT_BYTES_MAX];
  CHECK_INT(record(0).size, encode_habit(&s_store.habits[0], bytes));
  CHECK(memcmp(record(0).bytes, bytes, (size_t)record(0).size) == 0);
  CHECK_INT(s_answer.next, 1 + 256 * 4);
  ask(BACKUP_READ, s_answer.next);
  CHECK_INT(count_records(), 2);
  for (int i = 0; i < 2; i++) check_record(i, RECORD_HABIT, 4 + i);
  CHECK_INT(s_answer.next, BACKUP_NO_NEXT);
}

// The record first, then its blocks, oldest first. A block without a done day isn't there.
static void check_blocks_after_their_habit(void) {
  for (int in_54 = 0; in_54 < 2; in_54++) {
    start();
    add_long_habit(0, in_54);
    ask(BACKUP_READ, 1);
    check_record(0, RECORD_HABIT, 0);
    int at = 1;
    check_block(at++, RECORD_BLOCK, 53);
    CHECK_INT(ring_level(record(1).bytes + 1, 19844), 1);
    if (in_54) check_block(at++, RECORD_BLOCK, 54);
    check_block(at++, RECORD_BLOCK, 55);
    check_record(at, RECORD_HABIT, 1);
  }
}

static void check_damaged_block(void) {
  start();
  add_long_habit(0, true);
  s_failing_read = KEY_READ_BLOCKS + 54;
  ask(BACKUP_READ, 1);
  check_block(1, RECORD_BLOCK, 53);
  check_block(2, RECORD_NO_BLOCK, 54);
  CHECK_INT(record(2).size, 1);
  check_block(3, RECORD_BLOCK, 55);

  s_read_failures = 1;
  ask(BACKUP_READ, 1);
  check_block(2, RECORD_BLOCK, 54);

  // Neither the block nor the habit's own record is found: the block may well be there.
  s_failing_read = -1;
  s_missed = EVERY_KEY;
  ask(BACKUP_READ, 1);
  check_block(2, RECORD_NO_BLOCK, 54);
}

static void check_damaged_habit(void) {
  start();
  s_keys[42].bytes[0] = 9;
  CHECK_INT(persist_load(&s_store), LOADED);
  ask(BACKUP_READ, 0);
  CHECK_INT(s_answer.data[4], 0x3b);
  CHECK_INT(s_answer.data[6], 0x04);
  ask(BACKUP_READ, 1);
  check_record(2, RECORD_NO_HABIT, 2);
  CHECK_INT(record(2).size, 0);
  check_record(3, RECORD_HABIT, 3);
}

// The load didn't see a habit that is there: it can't be read, instead of not being there.
static void check_missed_habit(void) {
  start();
  s_missed = 42;
  s_misses = 1;
  CHECK_INT(persist_load(&s_store), LOADED);
  CHECK_INT(s_store.mask, 0x3b);
  ask(BACKUP_READ, 0);
  CHECK_INT(s_answer.data[4], 0x3b);
  CHECK_INT(s_answer.data[6], 0x04);
  check_shown(2, 3, "Journal");
  ask(BACKUP_READ, 1);
  check_record(2, RECORD_NO_HABIT, 2);
  check_record(3, RECORD_HABIT, 3);
}

// The head keeps the slot's bit until the habit's last key is gone, but doesn't show the habit. The next
// start finds it again, also when only its record is left.
static void check_failed_removal(void) {
  const int failing[] = {22054, 42}; // Stretch's block 54, and its record
  for (int i = 0; i < 2; i++) {
    start();
    add_long_habit(2, true);
    s_failing_write = failing[i];
    settings(2, "", NULL);
    ask(BACKUP_READ, 0);
    CHECK_INT(s_answer.data[4], 0x3f);
    CHECK_INT(count_records(), 5);
    check_shown(1, 1, "Meditate");
    check_shown(2, 3, "Journal");

    CHECK_INT(persist_load(&s_store), LOADED);
    ask(BACKUP_READ, 0);
    CHECK_INT(s_answer.data[4], 0x3f);
    CHECK_INT(count_records(), 6);
    check_shown(2, 2, "Stretch");
  }
}

// What the head shows is what is on the screen, also when it can't be stored.
static void check_unsaved_shown(void) {
  start();
  s_failing_write = 47;
  settings(7, "Swim", "blue");
  s_store.week_start = WEEK_FROM_SUNDAY;
  ask(BACKUP_READ, 0);
  CHECK_INT(s_answer.data[4], 0x3f);
  CHECK_INT(s_answer.data[5], 0);
  CHECK_INT(s_answer.data[13], WEEK_FROM_MONDAY);
  CHECK_INT(s_answer.data[17], WEEK_FROM_SUNDAY);
  check_shown(6, 7, "Swim");
}

// The habit and its first block are in one message, the last block in the next. In between, Select on
// the 19th takes 2025-12-19 out of the window: it was in the record, and is in the block.
static void check_day_leaves_between_messages(void) {
  start();
  add_long_habit(LONG, true);
  set_level(LONG, FIRST_DAY, 1);
  ask(BACKUP_READ, 1);
  Record sent = record(LONG);
  check_record(LONG, RECORD_HABIT, LONG);
  CHECK_INT(ring_level(sent.bytes + 11, FIRST_DAY), 1);
  int32_t next = s_answer.next;
  CHECK_INT(next, 1 + 256 * LONG + 1 + 54);

  set_level(LONG, TODAY + 1, 1);
  CHECK_INT(window_first_day(&persist_saved()->habits[LONG]), FIRST_DAY + 1);
  ask(BACKUP_READ, next);
  check_block(1, RECORD_BLOCK, 55);
  CHECK_INT(record(1).slot, LONG);
  CHECK_INT(ring_level(record(1).bytes + 1, FIRST_DAY), 1);
}

static void check_state(void) {
  start();
  int32_t state = persist_state();
  set_level(0, TODAY, 2);
  settings(0, "Books", "red");
  CHECK_INT(persist_state(), state);
  settings(7, "Swim", "blue"); // added
  CHECK(persist_state() != state);
  state = persist_state();
  settings(7, "", NULL); // removed
  CHECK(persist_state() != state);
  state = persist_state();
  settings(-1, NULL, NULL); // another header
  CHECK(persist_state() != state);
  state = persist_state();
  choose_week_start(WEEK_FROM_SUNDAY);
  CHECK(persist_state() != state);
  state = persist_state();
  choose_list_days(LIST_THIS_WEEK);
  CHECK(persist_state() != state);
  state = persist_state();
  choose_text_size(TEXT_SMALLER);
  CHECK(persist_state() != state);
  state = persist_state();
  persist_save_meta(&s_store); // the same ones
  CHECK_INT(persist_state(), state);
  ask(BACKUP_READ, 1);
  CHECK_INT(s_answer.state, state);

  for (int i = 0; i < 2; i++) { // loaded again, also within a second
    CHECK_INT(persist_load(&s_store), LOADED);
    CHECK(persist_state() != state);
    state = persist_state();
  }

  // A removal that fails halfway has already taken days away.
  add_long_habit(0, true);
  state = persist_state();
  s_failing_write = KEY_READ_BLOCKS + 54;
  settings(0, "", NULL);
  CHECK(!persist_exists(KEY_READ_BLOCKS + 53));
  CHECK(persist_state() != state);
  s_failing_write = -1;
}

// The stored level counts, and a new read first tries again to save.
static void check_unsaved(void) {
  start();
  int stored = habit_level(&s_store.habits[0], TODAY);
  s_failing_write = 40;
  set_level(0, TODAY, 2);
  ask(BACKUP_READ, 0);
  CHECK_INT(s_answer.data[12], 1);
  ask(BACKUP_READ, 1);
  CHECK_INT(ring_level(record(0).bytes + 11, TODAY), stored);

  s_failing_write = -1;
  ask(BACKUP_READ, 0);
  CHECK_INT(s_answer.data[12], 0);
  ask(BACKUP_READ, 1);
  CHECK_INT(ring_level(record(0).bytes + 11, TODAY), 2);
}

// Select, after the head, on a habit whose record is still to come, and the write fails. The last
// answer tells it, and doesn't save it: that would leave the phone with the old level and no word.
static void check_unsaved_on_the_way(void) {
  start();
  ask(BACKUP_READ, 0);
  CHECK_INT(s_answer.data[12], 0);
  int stored = habit_level(&s_store.habits[4], TODAY);
  s_failing_write = 44;
  set_level(4, TODAY, stored == 2 ? 1 : 2);
  ask(BACKUP_READ, 1);
  int32_t next = s_answer.next;
  CHECK_INT(next, 1 + 256 * 4);
  s_failing_write = -1;
  ask(BACKUP_READ, next);
  CHECK_INT(ring_level(record(0).bytes + 11, TODAY), stored);
  CHECK_INT(s_answer.next, BACKUP_NO_NEXT_UNSAVED);
  CHECK_INT(s_answer.result, BACKUP_OK);
  CHECK(!persist_all_saved());

  ask(BACKUP_READ, 0); // saves it
  ask(BACKUP_READ, next);
  CHECK_INT(s_answer.next, BACKUP_NO_NEXT);
}

static void check_refused(void) {
  start();
  const struct { int32_t step, at; } refused[] = {{BACKUP_READ, -1}, {BACKUP_READ, 1 + 256 * SLOTS},
                                                  {BACKUP_READ, INT32_MAX}, {9, 0}, {0, 0}};
  s_writes = 0;
  for (int i = 0; i < (int)ARRAY_LENGTH(refused); i++) {
    ask(refused[i].step, refused[i].at);
    CHECK_INT(s_answer.result, BACKUP_REFUSED);
    CHECK_INT(s_answer.request.step, refused[i].step);
    CHECK_INT(s_answer.request.at, refused[i].at);
    CHECK_INT(s_answer.next, BACKUP_NO_NEXT);
    CHECK_INT(s_answer.size, 0);
  }
  CHECK_INT(s_writes, 0);
  ask(BACKUP_READ, 256 * SLOTS); // the last cursor there can be
  CHECK_INT(s_answer.result, BACKUP_OK);
}

static void check_no_habits(void) {
  empty_storage();
  put(3, (const uint8_t[]){3, 0}, 2);
  CHECK_INT(persist_load(&s_store), LOADED);
  ask(BACKUP_READ, 0);
  CHECK_INT(s_answer.data[4], 0);
  CHECK_INT(s_answer.size, 20);
  ask(BACKUP_READ, s_answer.next);
  CHECK_INT(s_answer.result, BACKUP_OK);
  CHECK_INT(s_answer.size, 0);
  CHECK_INT(s_answer.next, BACKUP_NO_NEXT);
}

// The phone puts a backup back.

#define IMPORT 5000
#define PARTS_MAX 20

typedef struct {
  uint8_t data[PARTS_MAX][BACKUP_DATA_BYTES];
  int sizes[PARTS_MAX];
  int count;
  int records;
  uint8_t head[16];
} Export;

static void export(Export *out) {
  memset(out, 0, sizeof(*out));
  ask(BACKUP_READ, 0);
  memcpy(out->head, s_answer.data, sizeof(out->head));
  for (int32_t at = 1; at > 0 && out->count < PARTS_MAX; at = s_answer.next) {
    ask(BACKUP_READ, at);
    memcpy(out->data[out->count], s_answer.data, (size_t)s_answer.size);
    out->sizes[out->count++] = s_answer.size;
    out->records += count_records();
  }
  CHECK_INT(s_answer.next, BACKUP_NO_NEXT);
}

// What an export gave, put back on a watch with other habits, exports the same.
static void check_export_restored(void) {
  static Export before, after;
  start();
  add_long_habit(LONG, true);
  s_store.habits[1].carry = 40;
  s_store.habits[1].longest_before = 300;
  settings(9, "Swim", "blue");
  settings(4, "", NULL);
  settings(-1, NULL, NULL);
  choose_week_start(WEEK_FROM_SATURDAY);
  choose_list_days(LIST_THIS_WEEK);
  choose_text_size(TEXT_LARGER);
  export(&before);
  CHECK_INT(before.head[13], WEEK_FROM_SATURDAY);
  CHECK_INT(before.head[14], LIST_THIS_WEEK);
  CHECK_INT(before.head[15], TEXT_LARGER);
  CHECK(before.count > 1);

  start();
  add_long_habit(0, true);
  tell(BACKUP_BEGIN, IMPORT, 0, NULL, 0);
  check_answer(BACKUP_OK, 0, BACKUP_NO_EVENT);
  for (int i = 0; i < before.count; i++) {
    tell(BACKUP_PART, IMPORT, i, before.data[i], before.sizes[i]);
    check_answer(BACKUP_OK, i + 1, BACKUP_NO_EVENT);
  }
  const uint8_t end[] = {before.head[1], before.head[4], before.head[5], (uint8_t)before.records, 0,
                         before.head[13], before.head[14], before.head[15]};
  tell(BACKUP_END, IMPORT, before.count, end, sizeof(end));
  check_answer(BACKUP_OK, BACKUP_NO_NEXT, BACKUP_RESTORED);
  CHECK_INT(persist_load(&s_store), LOADED);
  export(&after);
  CHECK(memcmp(before.head, after.head, 8) == 0);
  CHECK_INT(after.head[13], WEEK_FROM_SATURDAY);
  CHECK_INT(after.head[14], LIST_THIS_WEEK);
  CHECK_INT(after.head[15], TEXT_LARGER);
  CHECK_INT(after.head[8] | after.head[9] << 8, IMPORT);
  CHECK_INT(after.records, before.records);
  CHECK(memcmp(before.data, after.data, sizeof(before.data)) == 0);
}

static void check_parts_in_order(void) {
  start();
  uint8_t first[BACKUP_DATA_BYTES], second[BACKUP_DATA_BYTES];
  int first_size = add_habit(first, 0, 0, "Read"), second_size = add_block(second, 0, 0, 53);
  tell(BACKUP_BEGIN, IMPORT, 0, NULL, 0);
  tell(BACKUP_PART, IMPORT, 0, first, first_size);
  check_answer(BACKUP_OK, 1, BACKUP_NO_EVENT);

  // The same part again: its answer got lost.
  s_writes = 0;
  tell(BACKUP_PART, IMPORT, 1, second, second_size);
  check_answer(BACKUP_OK, 2, BACKUP_NO_EVENT);
  tell(BACKUP_PART, IMPORT, 1, second, second_size);
  check_answer(BACKUP_OK, 2, BACKUP_NO_EVENT);
  CHECK_INT(s_writes, 1);

  // One that isn't next, and one of another import. The import itself goes on.
  tell(BACKUP_PART, IMPORT, 3, second, second_size);
  check_answer(BACKUP_REFUSED, 2, BACKUP_NO_EVENT);
  tell(BACKUP_PART, IMPORT, 0, first, first_size);
  check_answer(BACKUP_REFUSED, 2, BACKUP_NO_EVENT);
  tell(BACKUP_PART, IMPORT, -1, first, first_size);
  check_answer(BACKUP_REFUSED, 2, BACKUP_NO_EVENT);
  tell(BACKUP_PART, IMPORT + 1, 2, second, second_size);
  check_answer(BACKUP_REFUSED, BACKUP_NO_NEXT, BACKUP_NO_EVENT);
  end_import(IMPORT + 1, 2, 1, 2);
  check_answer(BACKUP_REFUSED, BACKUP_NO_NEXT, BACKUP_NO_EVENT);
  end_import(IMPORT, 1, 1, 2);
  check_answer(BACKUP_REFUSED, 2, BACKUP_NO_EVENT);
  CHECK_INT(s_writes, 1);
  end_import(IMPORT, 2, 1, 2);
  check_answer(BACKUP_OK, BACKUP_NO_NEXT, BACKUP_RESTORED);
  CHECK_INT(persist_load(&s_store), LOADED);
  CHECK_INT(s_store.mask, 1);
}

// Each ends the import: the phone doesn't know which records of the part were written.
static void check_import_refused(void) {
  enum { LONG_NAME, SLOT_10, TWICE, TWICE_LATER, NO_HABIT, OTHER_BLOCK, CUT_SHORT, NO_LENGTH, SHORT_BLOCK,
         LONG_BLOCK, UNREADABLE, NOTHING, TOO_MANY, OTHER_SLOTS, OTHER_HEADER, OTHER_WEEK_START,
         OTHER_LIST, OTHER_TEXT_SIZE, SHORT_END, PROBLEMS };
  for (int problem = 0; problem < PROBLEMS; problem++) {
    start();
    choose_text_size(TEXT_LARGER);
    uint8_t data[2 * BACKUP_DATA_BYTES];
    int size = add_habit(data, 0, 0, "Read");
    tell(BACKUP_BEGIN, IMPORT, 0, NULL, 0);
    if (problem == TWICE_LATER || problem >= TOO_MANY) {
      tell(BACKUP_PART, IMPORT, 0, data, size);
      check_answer(BACKUP_OK, 1, BACKUP_NO_EVENT);
    }
    if (problem == LONG_NAME) {
      data[2]++;
      memset(data + 3 + 103, 'x', 49);
      data[2] = 103 + 49;
      size = 3 + 103 + 49;
    }
    if (problem == SLOT_10) data[1] = 10;
    if (problem == TWICE) size = add_habit(data, size, 0, "Read");
    if (problem == NO_HABIT) size = add_block(data, 0, 0, 53), size = add_habit(data, size, 0, "Read");
    if (problem == OTHER_BLOCK) size = add_block(data, size, 0, 57); // its window starts in 55
    if (problem == CUT_SHORT) size--;
    if (problem == NO_LENGTH) data[size] = 1, data[size + 1] = 1, size += 2;
    if (problem == SHORT_BLOCK) size = add_block(data, size, 0, 53) - 1, data[size - 93] = 92;
    if (problem == LONG_BLOCK) size = add_block(data, size, 0, 53) + 1, data[size - 95] = 94;
    if (problem == UNREADABLE) data[size] = RECORD_NO_HABIT, data[size + 1] = 1, data[size + 2] = 0, size += 3;
    if (problem == NOTHING) size = 0;
    if (problem == TOO_MANY) end_import(IMPORT, 1, 1, 2);
    else if (problem == OTHER_SLOTS) end_import(IMPORT, 1, 3, 1);
    else if (problem == OTHER_HEADER) tell(BACKUP_END, IMPORT, 1, (uint8_t[]){HEADER_VALUES, 1, 0, 1, 0, 0, 0, 0}, 8);
    else if (problem == OTHER_WEEK_START) tell(BACKUP_END, IMPORT, 1, (uint8_t[]){0, 1, 0, 1, 0, 3, 0, 0}, 8);
    else if (problem == OTHER_LIST) tell(BACKUP_END, IMPORT, 1, (uint8_t[]){0, 1, 0, 1, 0, 0, 2, 0}, 8);
    else if (problem == OTHER_TEXT_SIZE) tell(BACKUP_END, IMPORT, 1, (uint8_t[]){0, 1, 0, 1, 0, 0, 0, TEXT_VALUES}, 8);
    else if (problem == SHORT_END) tell(BACKUP_END, IMPORT, 1, (uint8_t[]){0, 1, 0, 1, 0, 0, 0}, 7); // the build's before it
    else tell(BACKUP_PART, IMPORT, problem == TWICE_LATER, data, size);
    check_answer(BACKUP_REFUSED, BACKUP_NO_NEXT, BACKUP_NOT_RESTORED);
    end_import(IMPORT, 1, 1, 1);
    check_answer(BACKUP_REFUSED, BACKUP_NO_NEXT, BACKUP_NO_EVENT);
    check_old_habits(TEXT_LARGER);
  }

  // No habits at all, and numbers that aren't an import's.
  start();
  tell(BACKUP_BEGIN, IMPORT, 0, NULL, 0);
  end_import(IMPORT, 0, 0, 0);
  check_answer(BACKUP_REFUSED, BACKUP_NO_NEXT, BACKUP_NOT_RESTORED);
  for (int32_t id = -1; id <= 0; id++) {
    tell(BACKUP_BEGIN, id, 0, NULL, 0);
    check_answer(BACKUP_REFUSED, BACKUP_NO_NEXT, BACKUP_NO_EVENT);
    tell(BACKUP_PART, id, 0, NULL, 0);
    check_answer(BACKUP_REFUSED, BACKUP_NO_NEXT, BACKUP_NO_EVENT);
  }
  check_old_habits(TEXT_AUTO);
}

// The answer to `end` got lost: the import arrived, and it isn't done a second time.
static void check_end_twice(void) {
  start();
  uint8_t data[BACKUP_DATA_BYTES];
  int size = add_habit(data, 0, 3, "Read");
  tell(BACKUP_BEGIN, IMPORT, 0, NULL, 0);
  tell(BACKUP_PART, IMPORT, 0, data, size);
  end_import(IMPORT, 1, 8, 1);
  check_answer(BACKUP_OK, BACKUP_NO_NEXT, BACKUP_RESTORED);
  end_import(IMPORT, 1, 8, 1); // also before the load
  check_answer(BACKUP_DONE_BEFORE, BACKUP_NO_NEXT, BACKUP_NO_EVENT);
  CHECK_INT(persist_load(&s_store), LOADED);
  s_writes = 0;
  end_import(IMPORT, 1, 8, 1);
  check_answer(BACKUP_DONE_BEFORE, BACKUP_NO_NEXT, BACKUP_NO_EVENT);
  tell(BACKUP_BEGIN, IMPORT, 0, NULL, 0);
  check_answer(BACKUP_DONE_BEFORE, BACKUP_NO_NEXT, BACKUP_NO_EVENT);
  CHECK_INT(s_writes, 0);
  CHECK_INT(s_store.mask, 8);
}

// `begin` again, or for another import, starts from nothing.
static void check_restarted_import(void) {
  for (int32_t id = IMPORT; id <= IMPORT + 1; id++) {
    start();
    uint8_t data[BACKUP_DATA_BYTES];
    int size = add_habit(data, 0, 0, "Read");
    size = add_habit(data, size, 7, "Swim");
    tell(BACKUP_BEGIN, IMPORT, 0, NULL, 0);
    tell(BACKUP_PART, IMPORT, 0, data, size);
    tell(BACKUP_BEGIN, id, 0, NULL, 0);
    check_answer(BACKUP_OK, 0, BACKUP_NO_EVENT);
    CHECK(!persist_exists(50) && !persist_exists(57));
    size = add_habit(data, 0, 7, "Run");
    tell(BACKUP_PART, id, 0, data, size);
    check_answer(BACKUP_OK, 1, BACKUP_NO_EVENT);
    end_import(id, 1, 0x80, 1);
    check_answer(BACKUP_OK, BACKUP_NO_NEXT, BACKUP_RESTORED);
    CHECK_INT(persist_load(&s_store), LOADED);
    CHECK_INT(s_store.mask, 0x80);
    CHECK_STR(s_store.habits[7].name, "Run");
  }
}

static void check_import_not_saved(void) {
  const int failing[] = {50, 20553, 3, 57};
  for (int i = 0; i < 4; i++) {
    start();
    uint8_t data[BACKUP_DATA_BYTES];
    int size = add_block(data, add_habit(data, 0, 0, "Read"), 0, 53);
    if (i == 3) put(57, "\x04", 1); // in the way, and it can't be deleted
    s_failing_write = failing[i];
    tell(BACKUP_BEGIN, IMPORT, 0, NULL, 0);
    if (i < 3) tell(BACKUP_PART, IMPORT, 0, data, size);
    if (i == 2) end_import(IMPORT, 1, 1, 2);
    check_answer(BACKUP_NOT_SAVED, BACKUP_NO_NEXT, BACKUP_NOT_RESTORED);
    s_failing_write = -1;
    end_import(IMPORT, 1, 1, 2);
    check_answer(BACKUP_REFUSED, BACKUP_NO_NEXT, BACKUP_NO_EVENT);
    check_old_habits(TEXT_AUTO);
  }
}

// The phone gives up an import, whether the watch still has it or not: only that is told.
static void check_given_up(void) {
  for (int parts = -1; parts <= 1; parts++) { // -1: without a begin, as after a start
    start();
    uint8_t data[BACKUP_DATA_BYTES];
    int size = add_habit(data, 0, 0, "Read");
    if (parts >= 0) tell(BACKUP_BEGIN, IMPORT, 0, NULL, 0);
    if (parts > 0) tell(BACKUP_PART, IMPORT, 0, data, size);
    CHECK(backup_importing() == (parts >= 0));
    s_writes = 0;
    for (int i = 0; i < 2; i++) { // the second time its answer got lost
      tell(BACKUP_GIVE_UP, IMPORT, 0, NULL, 0);
      check_answer(BACKUP_OK, BACKUP_NO_NEXT, BACKUP_NOT_RESTORED);
      CHECK(!backup_importing());
    }
    CHECK_INT(s_writes, 0);
    end_import(IMPORT, 1, 1, 1);
    check_answer(BACKUP_REFUSED, BACKUP_NO_NEXT, BACKUP_NO_EVENT);
    check_old_habits(TEXT_AUTO);
  }

  // Not when another one goes on, nor when this one is what is stored.
  start();
  uint8_t data[BACKUP_DATA_BYTES];
  int size = add_habit(data, 0, 3, "Read");
  tell(BACKUP_BEGIN, IMPORT, 0, NULL, 0);
  tell(BACKUP_GIVE_UP, IMPORT + 1, 0, NULL, 0);
  check_answer(BACKUP_REFUSED, BACKUP_NO_NEXT, BACKUP_NO_EVENT);
  CHECK(backup_importing());
  tell(BACKUP_PART, IMPORT, 0, data, size);
  end_import(IMPORT, 1, 8, 1);
  check_answer(BACKUP_OK, BACKUP_NO_NEXT, BACKUP_RESTORED);
  CHECK(!backup_importing());
  tell(BACKUP_GIVE_UP, IMPORT, 0, NULL, 0);
  check_answer(BACKUP_DONE_BEFORE, BACKUP_NO_NEXT, BACKUP_NO_EVENT);
  CHECK_INT(persist_load(&s_store), LOADED);
  CHECK_INT(s_store.mask, 8);
}

// What the tests share.

static void tell(BackupStep step, int32_t run, int32_t at, const void *data, int size) {
  BackupRequest request = {.step = step, .run = run, .at = at, .data = data, .size = size};
  memset(&s_answer, 0xAA, sizeof(s_answer));
  s_event = backup_answer(&request, &s_store, TODAY, &s_answer);
  CHECK_INT(s_answer.request.step, step);
  CHECK_INT(s_answer.request.run, run);
  CHECK_INT(s_answer.request.at, at);
  CHECK_INT(s_answer.size, 0);
}

static void check_answer(int result, int32_t next, BackupEvent event) {
  CHECK_INT(s_answer.result, result);
  CHECK_INT(s_answer.next, next);
  CHECK_INT(s_event, event);
}

// Adds a habit since 2024-05-01, done on the first and the last day. Returns the new size.
static int add_habit(uint8_t *data, int size, int slot, const char *name) {
  Habit habit;
  store_default_habit(&habit, slot, 19844);
  strcpy(habit.name, name);
  habit_set_level(&habit, TODAY, 1);
  int bytes = encode_habit(&habit, data + size + 3);
  data[size] = RECORD_HABIT;
  data[size + 1] = (uint8_t)slot;
  data[size + 2] = (uint8_t)bytes;
  return size + 3 + bytes;
}

static int add_block(uint8_t *data, int size, int slot, int block) {
  data[size] = RECORD_BLOCK;
  data[size + 1] = (uint8_t)slot;
  data[size + 2] = 1 + DAYS_BYTES;
  data[size + 3] = (uint8_t)block;
  memset(data + size + 4, 0x55, DAYS_BYTES);
  return size + 4 + DAYS_BYTES;
}

static void end_import(int32_t run, int32_t at, uint16_t slots, int records) {
  const uint8_t end[] = {HEADER_NONE, (uint8_t)(slots & 0xff), (uint8_t)(slots >> 8), (uint8_t)records, 0,
                         WEEK_FROM_SUNDAY, LIST_THIS_WEEK, TEXT_LARGER};
  tell(BACKUP_END, run, at, end, sizeof(end));
}

// The sample habits are still what is stored.
static void check_old_habits(int text_size) {
  Store samples;
  sample_store(&samples, TODAY);
  samples.header = HEADER_DOTS;
  samples.text_size = (uint8_t)text_size;
  CHECK_INT(persist_load(&s_store), LOADED);
  CHECK(memcmp(&s_store, &samples, sizeof(samples)) == 0);
}

static void ask(int32_t step, int32_t at) {
  BackupRequest request = {.step = step, .run = 77, .at = at};
  memset(&s_answer, 0xAA, sizeof(s_answer));
  s_event = backup_answer(&request, &s_store, TODAY, &s_answer);
  CHECK_INT(s_event, BACKUP_NO_EVENT);
  CHECK(s_answer.size >= 0 && s_answer.size <= BACKUP_DATA_BYTES);
}

// A size of -1 when there is none. The head's come after its own bytes.
static Record record(int index) {
  static const uint8_t NOTHING[1 + DAYS_BYTES];
  int at = s_answer.request.at == 0 ? 20 : 0;
  while (at + 3 <= s_answer.size) {
    const uint8_t *bytes = s_answer.data + at;
    if (index-- == 0) return (Record){bytes[0], bytes[1], bytes[2], bytes + 3};
    at += 3 + bytes[2];
  }
  return (Record){-1, -1, -1, NOTHING};
}

static int count_records(void) {
  int count = 0;
  while (record(count).size >= 0) count++;
  return count;
}

static void check_record(int index, int kind, int slot) {
  CHECK_INT(record(index).kind, kind);
  CHECK_INT(record(index).slot, slot);
}

// A habit in the head.
static void check_shown(int index, int slot, const char *name) {
  Record shown = record(index);
  check_record(index, RECORD_SHOWN, slot);
  CHECK_INT(shown.size, 2 + (int)strlen(name));
  CHECK(memcmp(shown.bytes + 2, name, strlen(name)) == 0);
}

static void check_block(int index, int kind, int block) {
  CHECK_INT(record(index).kind, kind);
  CHECK_INT(record(index).bytes[0], block);
}

// The sample habits, stored.
static void start(void) {
  empty_storage();
  put_samples(TODAY);
  CHECK_INT(persist_load(&s_store), LOADED);
  CHECK(persist_all_saved());
}

// Read, since 2024-05-01, with done days in the blocks 53, 54 (or not) and 55, and today.
static void add_long_habit(int slot, bool in_54) {
  settings(slot, "", NULL);
  s_store.mask |= (uint16_t)(1u << slot);
  s_store.habits[slot] = sample_habit(slot, 19844);
  set_level(slot, 19844, 1);
  if (in_54) set_level(slot, BLOCK_54 + 28, 2);
  set_level(slot, 20300, 1);
  set_level(slot, TODAY, 1);
}

static void set_level(int slot, int32_t day, int level) {
  CHECK(habit_set_level(&s_store.habits[slot], day, level));
  persist_save(&s_store, (uint16_t)(1u << slot));
}

static void choose_week_start(int week_start) {
  s_store.week_start = (uint8_t)week_start;
  CHECK(persist_save_meta(&s_store));
}

static void choose_list_days(int list_days) {
  s_store.list_days = (uint8_t)list_days;
  CHECK(persist_save_meta(&s_store));
}

static void choose_text_size(int text_size) {
  s_store.text_size = (uint8_t)text_size;
  CHECK(persist_save_meta(&s_store));
}

// A slot's name and colour as the settings page changes them; slot -1: no header.
static void settings(int slot, const char *name, const char *color) {
  if (slot < 0) {
    s_store.header = HEADER_NONE;
    CHECK(persist_save_meta(&s_store));
    return;
  }
  if (name[0] == '\0') {
    s_store.mask &= (uint16_t)~(1u << slot);
  } else {
    if (!store_has(&s_store, slot)) store_default_habit(&s_store.habits[slot], slot, TODAY);
    s_store.mask |= (uint16_t)(1u << slot);
    strcpy(s_store.habits[slot].name, name);
    s_store.habits[slot].color = color_index(color);
  }
  persist_save(&s_store, (uint16_t)(1u << slot));
}

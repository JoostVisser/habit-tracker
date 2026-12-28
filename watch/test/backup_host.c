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
static Store s_store;

static void check_shared_records(void);
static void check_head(void);
static void check_sample_habits(void);
static void check_blocks_after_their_habit(void);
static void check_damaged_block(void);
static void check_damaged_habit(void);
static void check_missed_habit(void);
static void check_day_leaves_between_messages(void);
static void check_state(void);
static void check_unsaved(void);
static void check_unsaved_on_the_way(void);
static void check_refused(void);
static void check_no_habits(void);

static void ask(int32_t step, int32_t at);
static Record record(int index);
static int count_records(void);
static void check_record(int index, int kind, int slot);
static void check_block(int index, int kind, int block);
static void start(void);
static void add_long_habit(int slot, bool in_54);
static void set_level(int slot, int32_t day, int level);
static void settings(int slot, const char *name, const char *color);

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
  check_day_leaves_between_messages();
  check_state();
  check_unsaved();
  check_unsaved_on_the_way();
  check_refused();
  check_no_habits();
  return checks_done("backup");
}

// The bytes that the phone's test reads as well: habits, an older block and the head.
static void check_shared_records(void) {
  empty_storage();
  put(3, (const uint8_t[]){3, HEADER_DATE}, 2);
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
  CHECK_INT(persist_load(&s_store, STORED_TODAY), LOADED);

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
  const uint8_t head[] = {1, HEADER_DATE, TODAY & 0xff, TODAY >> 8, 0x3f, 0, 0, 0, 0, 0, 0, 0, 0};
  CHECK_INT(s_answer.size, sizeof(head));
  CHECK(memcmp(s_answer.data, head, sizeof(head)) == 0);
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
  CHECK_INT(persist_load(&s_store, TODAY), LOADED);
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
  CHECK_INT(persist_load(&s_store, TODAY), LOADED);
  CHECK_INT(s_store.mask, 0x3b);
  ask(BACKUP_READ, 0);
  CHECK_INT(s_answer.data[4], 0x3b);
  CHECK_INT(s_answer.data[6], 0x04);
  ask(BACKUP_READ, 1);
  check_record(2, RECORD_NO_HABIT, 2);
  check_record(3, RECORD_HABIT, 3);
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
  persist_save_meta(&s_store); // the same one
  CHECK_INT(persist_state(), state);
  ask(BACKUP_READ, 1);
  CHECK_INT(s_answer.state, state);

  for (int i = 0; i < 2; i++) { // loaded again, also within a second
    CHECK_INT(persist_load(&s_store, TODAY), LOADED);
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
  const BackupRequest refused[] = {{BACKUP_READ, 77, -1}, {BACKUP_READ, 77, 1 + 256 * SLOTS},
                                   {BACKUP_READ, 77, INT32_MAX}, {9, 77, 0}, {0, 77, 0}};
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
  CHECK_INT(persist_load(&s_store, TODAY), LOADED);
  ask(BACKUP_READ, 0);
  CHECK_INT(s_answer.data[4], 0);
  ask(BACKUP_READ, s_answer.next);
  CHECK_INT(s_answer.result, BACKUP_OK);
  CHECK_INT(s_answer.size, 0);
  CHECK_INT(s_answer.next, BACKUP_NO_NEXT);
}

// What the tests share.

static void ask(int32_t step, int32_t at) {
  BackupRequest request = {step, 77, at};
  memset(&s_answer, 0xAA, sizeof(s_answer));
  backup_answer(&request, &s_store, TODAY, &s_answer);
  CHECK(s_answer.size >= 0 && s_answer.size <= BACKUP_DATA_BYTES);
}

// A size of -1 when there is none.
static Record record(int index) {
  static const uint8_t NOTHING[1 + DAYS_BYTES];
  int at = 0;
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

static void check_block(int index, int kind, int block) {
  CHECK_INT(record(index).kind, kind);
  CHECK_INT(record(index).bytes[0], block);
}

// The sample habits, stored.
static void start(void) {
  empty_storage();
  CHECK_INT(persist_load(&s_store, TODAY), LOADED);
  CHECK(persist_all_saved());
}

// Read, since 2024-05-01, with done days in the blocks 53, 54 (or not) and 55, and today.
static void add_long_habit(int slot, bool in_54) {
  settings(slot, "", NULL);
  s_store.mask |= (uint16_t)(1u << slot);
  store_default_habit(&s_store.habits[slot], slot, 19844);
  set_level(slot, 19844, 1);
  if (in_54) set_level(slot, BLOCK_54 + 28, 2);
  set_level(slot, 20300, 1);
  set_level(slot, TODAY, 1);
}

static void set_level(int slot, int32_t day, int level) {
  CHECK(habit_set_level(&s_store.habits[slot], day, level));
  persist_save(&s_store, (uint16_t)(1u << slot));
}

// A slot's name and colour as the settings page changes them; slot -1: the date as the header.
static void settings(int slot, const char *name, const char *color) {
  if (slot < 0) {
    s_store.header = HEADER_DATE;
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

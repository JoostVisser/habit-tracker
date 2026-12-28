#include "backup.h"

#include <string.h>

#include "archive.h"
#include "persist_store.h"

#define HEAD_VERSION 1
#define HEAD_BYTES 13
// A cursor after the head is 1 + 256 * slot + part: part 0 is the habit's record, 1 + b its block b.
#define PARTS 256
#define LAST_CURSOR (PARTS * SLOTS)
#define ALL_PARTS (-1)
#define RECORD_HEADER_BYTES 3 // kind, slot, and the length of what follows

_Static_assert(1 + LAST_BLOCK < PARTS, "every block has a part");

static void add_head(BackupAnswer *answer, int32_t today);
static int32_t add_records(BackupAnswer *answer, int32_t cursor);
static int add_slot(BackupAnswer *answer, int slot, int part, bool unreadable);
static bool add_habit(BackupAnswer *answer, int slot);
static bool add_block(BackupAnswer *answer, int slot, int32_t block);
static uint8_t *add_record(BackupAnswer *answer, BackupRecord kind, int slot, int size);
static void put_u16(uint8_t *out, uint16_t value);

void backup_answer(const BackupRequest *request, const Store *store, int32_t today,
                   BackupAnswer *answer) {
  bool known = request->step == BACKUP_READ && request->at >= 0 && request->at <= LAST_CURSOR;
  answer->request = *request;
  answer->result = known ? BACKUP_OK : BACKUP_REFUSED;
  answer->next = BACKUP_NO_NEXT;
  answer->size = 0;
  if (known && request->at == 0) {
    persist_save(store, 0); // tries again what isn't saved
    add_head(answer, today);
    answer->next = 1;
  } else if (known) {
    answer->next = add_records(answer, request->at);
    if (answer->next == BACKUP_NO_NEXT && !persist_all_saved()) answer->next = BACKUP_NO_NEXT_UNSAVED;
  }
  answer->state = persist_state();
}

static void add_head(BackupAnswer *answer, int32_t today) {
  const Store *saved = persist_saved();
  uint32_t id = persist_id();
  uint8_t *head = answer->data;
  answer->size = HEAD_BYTES;
  head[0] = HEAD_VERSION;
  head[1] = saved->header;
  put_u16(head + 2, (uint16_t)today);
  put_u16(head + 4, saved->mask);
  put_u16(head + 6, persist_unreadable());
  put_u16(head + 8, (uint16_t)id);
  put_u16(head + 10, (uint16_t)(id >> 16));
  head[12] = !persist_all_saved();
}

// Returns the cursor of the first record that didn't fit.
static int32_t add_records(BackupAnswer *answer, int32_t cursor) {
  int part = (cursor - 1) % PARTS;
  uint16_t unreadable = persist_unreadable();
  for (int slot = (cursor - 1) / PARTS; slot < SLOTS; slot++) {
    part = add_slot(answer, slot, part, (unreadable >> slot) & 1);
    if (part != ALL_PARTS) return 1 + PARTS * slot + part;
    part = 0;
  }
  return BACKUP_NO_NEXT;
}

// The slot's records from this part on; returns the part that didn't fit, or ALL_PARTS. The habit goes
// before its blocks: a day that leaves the window between two messages is then in both, not in neither.
static int add_slot(BackupAnswer *answer, int slot, int part, bool unreadable) {
  const Store *saved = persist_saved();
  if (unreadable) {
    return part > 0 || add_record(answer, RECORD_NO_HABIT, slot, 0) ? ALL_PARTS : 0;
  }
  if (!store_has(saved, slot)) return ALL_PARTS;
  if (part == 0 && !add_habit(answer, slot)) return 0;

  const Habit *habit = &saved->habits[slot];
  int32_t since = habit_since(habit), window = window_first_day(habit);
  if (since >= window) return ALL_PARTS;
  int32_t block = since / BLOCK_DAYS;
  if (block < part - 1) block = part - 1;
  for (; block <= (window - 1) / BLOCK_DAYS; block++) {
    if (!add_block(answer, slot, block)) return 1 + (int)block;
  }
  return ALL_PARTS;
}

static bool add_habit(BackupAnswer *answer, int slot) {
  const Habit *habit = &persist_saved()->habits[slot];
  int size = HABIT_FIXED_BYTES + (int)strlen(habit->name);
  uint8_t *bytes = add_record(answer, RECORD_HABIT, slot, size);
  if (bytes) encode_habit(habit, bytes);
  return bytes != NULL;
}

// True, adding nothing, for a block without a done day.
static bool add_block(BackupAnswer *answer, int slot, int32_t block) {
  uint8_t days[DAYS_BYTES];
  ArchiveRead read = persist_read_block(slot, block, days);
  if (read == ARCHIVE_NONE) return true;
  bool found = read == ARCHIVE_FOUND;
  uint8_t *bytes = add_record(answer, found ? RECORD_BLOCK : RECORD_NO_BLOCK, slot,
                              found ? 1 + DAYS_BYTES : 1);
  if (!bytes) return false;
  bytes[0] = (uint8_t)block;
  if (found) memcpy(bytes + 1, days, DAYS_BYTES);
  return true;
}

// Where its bytes go; NULL, adding nothing, when they don't fit.
static uint8_t *add_record(BackupAnswer *answer, BackupRecord kind, int slot, int size) {
  if (answer->size + RECORD_HEADER_BYTES + size > BACKUP_DATA_BYTES) return NULL;
  uint8_t *record = answer->data + answer->size;
  answer->size += RECORD_HEADER_BYTES + size;
  record[0] = (uint8_t)kind;
  record[1] = (uint8_t)slot;
  record[2] = (uint8_t)size;
  return record + RECORD_HEADER_BYTES;
}

static void put_u16(uint8_t *out, uint16_t value) {
  out[0] = (uint8_t)(value & 0xff);
  out[1] = (uint8_t)(value >> 8);
}

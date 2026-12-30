#include "backup.h"

#include <string.h>

#include "archive.h"
#include "persist_store.h"

#define HEAD_VERSION 2
#define HEAD_BYTES 20 // then a record for each habit on the screen
// The header, the slots, the number of records, the week start, the list's days and the text size.
#define END_BYTES 8
// A cursor after the head is 1 + 256 * slot + part: part 0 is the habit's record, 1 + b its block b.
#define PARTS 256
#define LAST_CURSOR (PARTS * SLOTS)
#define ALL_PARTS (-1)
#define RECORD_HEADER_BYTES 3 // kind, slot, and the length of what follows
#define SHOWN_FIXED_BYTES 2   // colour and max level, before the name

_Static_assert(1 + LAST_BLOCK < PARTS, "every block has a part");
_Static_assert(HEAD_BYTES + SLOTS * (RECORD_HEADER_BYTES + SHOWN_FIXED_BYTES + NAME_BYTES) <=
               BACKUP_DATA_BYTES, "the head has room for every habit");

// The import that is going on: what storage doesn't tell. An app that closes forgets it.
static struct {
  int32_t id;   // 0: none
  int32_t next; // the part
  uint16_t slots;
  int records;
} s_import;

static void answer_read(const BackupRequest *request, const Store *store, int32_t today,
                        BackupAnswer *answer);
static void add_head(BackupAnswer *answer, const Store *store, int32_t today);
static void add_shown(BackupAnswer *answer, int slot, const Habit *habit);
static int32_t add_records(BackupAnswer *answer, int32_t cursor);
static int add_slot(BackupAnswer *answer, int slot, int part, bool unreadable);
static bool add_habit(BackupAnswer *answer, int slot);
static bool add_block(BackupAnswer *answer, int slot, int32_t block);
static uint8_t *add_record(BackupAnswer *answer, BackupRecord kind, int slot, int size);
static void put_u16(uint8_t *out, uint16_t value);

static BackupEvent answer_import(const BackupRequest *request, BackupAnswer *answer);
static BackupEvent give_up(int32_t id, BackupAnswer *answer);
static ImportResult do_step(const BackupRequest *request);
static ImportResult begin(int32_t id);
static ImportResult store_part(const uint8_t *data, int size);
static ImportResult store_record(BackupRecord kind, int slot, const uint8_t *bytes, int size);
static ImportResult finish(const uint8_t *data, int size);
static uint16_t get_u16(const uint8_t *in);

BackupEvent backup_answer(const BackupRequest *request, const Store *store, int32_t today,
                          BackupAnswer *answer) {
  BackupEvent event = BACKUP_NO_EVENT;
  answer->request = *request;
  answer->result = BACKUP_REFUSED;
  answer->next = BACKUP_NO_NEXT;
  answer->size = 0;
  if (request->step == BACKUP_READ) {
    answer_read(request, store, today, answer);
  } else if (request->step >= BACKUP_BEGIN && request->step <= BACKUP_GIVE_UP && request->run > 0) {
    event = answer_import(request, answer);
  }
  answer->state = persist_state();
  return event;
}

bool backup_importing(void) {
  return s_import.id != 0;
}

static void answer_read(const BackupRequest *request, const Store *store, int32_t today,
                        BackupAnswer *answer) {
  // The settings page would show no habits, and every slot as free.
  if (!persist_loaded()) return;
  bool known = request->at >= 0 && request->at <= LAST_CURSOR;
  if (known) answer->result = BACKUP_OK;
  if (known && request->at == 0) {
    persist_save(store, 0); // tries again what isn't saved
    add_head(answer, store, today);
    answer->next = 1;
  } else if (known) {
    answer->next = add_records(answer, request->at);
    if (answer->next == BACKUP_NO_NEXT && !persist_all_saved()) answer->next = BACKUP_NO_NEXT_UNSAVED;
  }
}

// What is stored, for the backup, and then what is on the screen, for the settings page. They differ
// when a change isn't saved, or a removal failed.
static void add_head(BackupAnswer *answer, const Store *store, int32_t today) {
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
  head[13] = saved->week_start;
  head[14] = saved->list_days;
  head[15] = saved->text_size;
  head[16] = store->header;
  head[17] = store->week_start;
  head[18] = store->list_days;
  head[19] = store->text_size;
  for (int i = 0; i < SLOTS; i++) {
    if (store_has(store, i)) add_shown(answer, i, &store->habits[i]);
  }
}

static void add_shown(BackupAnswer *answer, int slot, const Habit *habit) {
  size_t length = strlen(habit->name);
  uint8_t *bytes = add_record(answer, RECORD_SHOWN, slot, SHOWN_FIXED_BYTES + (int)length);
  bytes[0] = habit->color;
  bytes[1] = habit->max_level;
  memcpy(bytes + SHOWN_FIXED_BYTES, habit->name, length);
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

// A message comes again when its answer got lost: what it asks was done then, and isn't done twice.
static BackupEvent answer_import(const BackupRequest *request, BackupAnswer *answer) {
  bool part = request->step == BACKUP_PART;
  if (!part && (uint32_t)request->run == persist_id()) {
    answer->result = BACKUP_DONE_BEFORE;
    return BACKUP_NO_EVENT;
  }
  if (request->step == BACKUP_GIVE_UP) return give_up(request->run, answer);
  if (request->step != BACKUP_BEGIN) {
    if (request->run != s_import.id) return BACKUP_NO_EVENT;
    answer->next = s_import.next;
    if (part && request->at >= 0 && request->at == s_import.next - 1) answer->result = BACKUP_OK;
    if (request->at != s_import.next) return BACKUP_NO_EVENT;
  }

  ImportResult result = do_step(request);
  if (result != IMPORT_DONE) {
    s_import.id = 0;
    answer->result = result == IMPORT_REFUSED ? BACKUP_REFUSED : BACKUP_NOT_SAVED;
    answer->next = BACKUP_NO_NEXT;
    return BACKUP_NOT_RESTORED;
  }
  answer->result = BACKUP_OK;
  answer->next = s_import.id ? s_import.next : BACKUP_NO_NEXT;
  return s_import.id ? BACKUP_NO_EVENT : BACKUP_RESTORED;
}

// Touches no storage: what came of it stays on the side that isn't in use, which is cleared later.
static BackupEvent give_up(int32_t id, BackupAnswer *answer) {
  if (s_import.id != 0 && s_import.id != id) return BACKUP_NO_EVENT; // another one goes on
  s_import.id = 0;
  answer->result = BACKUP_OK;
  return BACKUP_NOT_RESTORED;
}

static ImportResult do_step(const BackupRequest *request) {
  if (request->step == BACKUP_BEGIN) return begin(request->run);
  if (request->step == BACKUP_PART) return store_part(request->data, request->size);
  return finish(request->data, request->size);
}

static ImportResult begin(int32_t id) {
  memset(&s_import, 0, sizeof(s_import));
  s_import.id = id;
  return persist_import_begin();
}

static ImportResult store_part(const uint8_t *data, int size) {
  if (size == 0) return IMPORT_REFUSED;
  while (size > 0) {
    int record = size < RECORD_HEADER_BYTES ? size + 1 : RECORD_HEADER_BYTES + data[2];
    if (record > size) return IMPORT_REFUSED; // cut short
    ImportResult result = store_record((BackupRecord)data[0], data[1], data + RECORD_HEADER_BYTES, data[2]);
    if (result != IMPORT_DONE) return result;
    s_import.records++;
    data += record;
    size -= record;
  }
  s_import.next++;
  return IMPORT_DONE;
}

static ImportResult store_record(BackupRecord kind, int slot, const uint8_t *bytes, int size) {
  if (kind == RECORD_BLOCK && size == 1 + DAYS_BYTES) {
    return persist_import_block(slot, bytes[0], bytes + 1);
  }
  if (kind != RECORD_HABIT || slot >= SLOTS || ((s_import.slots >> slot) & 1)) return IMPORT_REFUSED;
  s_import.slots |= (uint16_t)(1u << slot);
  return persist_import_habit(slot, bytes, size);
}

// What the phone says that it sent has to be what came.
static ImportResult finish(const uint8_t *data, int size) {
  if (size != END_BYTES || s_import.slots == 0 || get_u16(data + 1) != s_import.slots ||
      get_u16(data + 3) != s_import.records) {
    return IMPORT_REFUSED;
  }
  Meta meta = {.header = data[0], .id = (uint32_t)s_import.id, .week_start = data[5],
               .list_days = data[6], .text_size = data[7]};
  ImportResult result = persist_import_finish(&meta);
  if (result == IMPORT_DONE) s_import.id = 0;
  return result;
}

static uint16_t get_u16(const uint8_t *in) {
  return (uint16_t)(in[0] | in[1] << 8);
}

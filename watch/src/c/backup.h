// The phone's backup messages and their answers: the phone asks for what is stored, or puts a backup
// back in its place, and the watch only answers. The messages are in docs/architecture.md, Backup. No SDK calls here.
#pragma once
#include <stdint.h>

#include "store.h"

#define BACKUP_DATA_BYTES 560
#define BACKUP_NO_NEXT (-1)
#define BACKUP_NO_NEXT_UNSAVED (-2) // nor is everything saved, so a change may not be in the answers

typedef enum {
  BACKUP_READ = 1,
  // An import, that replaces every habit once the last step is done: see persist_store.h.
  BACKUP_BEGIN,
  BACKUP_PART,
  BACKUP_END,
  BACKUP_GIVE_UP, // the phone won't go on with this import, which the watch may have forgotten
} BackupStep;

typedef enum {
  BACKUP_OK = 1,
  BACKUP_DONE_BEFORE,  // this import is what is stored
  // An unknown step, a cursor that can't be, a part that isn't the next one, or what can't be part of
  // a backup. That last one ends the import.
  BACKUP_REFUSED,
  BACKUP_NOT_SAVED, // the storage failed, and the import has ended
} BackupResult;

// What a record holds, in the answer's data and in an import's parts: there only the first two.
typedef enum {
  RECORD_HABIT = 1,       // its bytes in storage
  RECORD_BLOCK,           // the block's number, and its days
  RECORD_NO_HABIT,        // a habit that can't be read; no bytes
  RECORD_NO_BLOCK,        // the number of a block that can't be read, or isn't known to be there
  RECORD_SHOWN,           // only in the head: a habit on the screen; its colour, max level and name
} BackupRecord;

typedef struct {
  int32_t step; // a BackupStep
  int32_t run;  // the phone's number for this read; the id of the import
  int32_t at;   // the cursor: 0, or the last answer's `next`; the number of the import's part
  const uint8_t *data; // BACKUP_PART: records; BACKUP_END: see END_BYTES in backup.c
  int size;
} BackupRequest;

typedef struct {
  BackupRequest request; // the one it answers
  int32_t next;          // the next cursor or part, or a BACKUP_NO_NEXT
  int32_t state;         // persist_state
  BackupResult result;
  int size;
  uint8_t data[BACKUP_DATA_BYTES];
} BackupAnswer;

// What the watch has to do after its answer.
typedef enum {
  BACKUP_NO_EVENT,
  BACKUP_RESTORED,     // other habits are stored now: load them
  BACKUP_NOT_RESTORED, // an import failed, or the phone gave it up
} BackupEvent;

// `store` is the one in memory: cursor 0 first saves what of it isn't stored yet.
BackupEvent backup_answer(const BackupRequest *request, const Store *store, int32_t today,
                          BackupAnswer *answer);
// An import has begun, and its next part or its end is still to come.
bool backup_importing(void);

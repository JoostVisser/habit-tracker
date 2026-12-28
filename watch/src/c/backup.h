// The phone's backup messages and their answers: the phone asks, and the watch only answers, from what
// is stored. The messages are in docs/architecture.md, Backup. No SDK calls here.
#pragma once
#include <stdint.h>

#include "store.h"

#define BACKUP_DATA_BYTES 560
#define BACKUP_NO_NEXT (-1)
#define BACKUP_NO_NEXT_UNSAVED (-2) // nor is everything saved, so a change may not be in the answers

typedef enum { BACKUP_READ = 1 } BackupStep;

typedef enum {
  BACKUP_OK = 1,
  BACKUP_REFUSED = 3, // an unknown step, or a cursor that can't be: nothing was done
} BackupResult;

// What a record of the answer's data holds.
typedef enum {
  RECORD_HABIT = 1,       // its bytes in storage
  RECORD_BLOCK,           // the block's number, and its days
  RECORD_NO_HABIT,        // a habit that can't be read; no bytes
  RECORD_NO_BLOCK,        // the number of a block that can't be read, or isn't known to be there
} BackupRecord;

typedef struct {
  int32_t step; // a BackupStep
  int32_t run;  // the phone's number for this read
  int32_t at;   // the cursor: 0, or the last answer's `next`
} BackupRequest;

typedef struct {
  BackupRequest request; // the one it answers
  int32_t next;          // the next cursor, or a BACKUP_NO_NEXT
  int32_t state;         // persist_state
  BackupResult result;
  int size;
  uint8_t data[BACKUP_DATA_BYTES];
} BackupAnswer;

// `store` is the one in memory: cursor 0 first saves what of it isn't stored yet.
void backup_answer(const BackupRequest *request, const Store *store, int32_t today,
                   BackupAnswer *answer);

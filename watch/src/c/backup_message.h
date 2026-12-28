// Reads a backup message from the phone, and sends the answer.
#pragma once
#include <pebble.h>

#include "backup.h"

// False, reading nothing, for any other message. The request's data stays the message's.
bool backup_read(DictionaryIterator *message, BackupRequest *request);
// Gives up when it can't be sent: the phone asks again.
void backup_send(const BackupAnswer *answer);

#include "backup_message.h"

#include "settings_message.h"

static DictionaryResult write_answer(DictionaryIterator *message, const BackupAnswer *answer);
static void log_error(int code);

bool backup_read(DictionaryIterator *message, BackupRequest *request) {
  *request = (BackupRequest){.at = -1}; // a missing field is refused
  if (!message_int(message, MESSAGE_KEY_BackupStep, &request->step)) return false;
  message_int(message, MESSAGE_KEY_BackupRun, &request->run);
  message_int(message, MESSAGE_KEY_BackupAt, &request->at);
  const Tuple *data = dict_find(message, MESSAGE_KEY_BackupData);
  if (data && data->type == TUPLE_BYTE_ARRAY) {
    request->data = data->value->data;
    request->size = data->length;
  }
  return true;
}

void backup_send(const BackupAnswer *answer) {
  DictionaryIterator *message;
  AppMessageResult result = app_message_outbox_begin(&message);
  if (result != APP_MSG_OK) {
    log_error(result);
    return;
  }
  DictionaryResult written = write_answer(message, answer);
  if (written != DICT_OK) log_error(written);
  result = app_message_outbox_send();
  if (result != APP_MSG_OK) log_error(result);
}

static DictionaryResult write_answer(DictionaryIterator *message, const BackupAnswer *answer) {
  int written = dict_write_int32(message, MESSAGE_KEY_BackupStep, answer->request.step);
  written |= dict_write_int32(message, MESSAGE_KEY_BackupRun, answer->request.run);
  written |= dict_write_int32(message, MESSAGE_KEY_BackupAt, answer->request.at);
  written |= dict_write_int32(message, MESSAGE_KEY_BackupNext, answer->next);
  written |= dict_write_int32(message, MESSAGE_KEY_BackupState, answer->state);
  if (answer->size > 0) {
    written |= dict_write_data(message, MESSAGE_KEY_BackupData, answer->data, (uint16_t)answer->size);
  }
  // Without it the phone gives up: records that didn't fit must not go unnoticed.
  if (written == DICT_OK) {
    written = dict_write_int32(message, MESSAGE_KEY_BackupResult, answer->result);
  }
  return (DictionaryResult)written;
}

static void log_error(int code) {
  APP_LOG(APP_LOG_LEVEL_ERROR, "HZ1 error backup code=%d", code);
}

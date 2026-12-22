// The few SDK calls persist_store.c makes, for the host tests: storage in memory that can fail.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define APP_LOG_LEVEL_ERROR 1
#define APP_LOG(level, ...) ((void)(level))

int persist_read_data(uint32_t key, void *buffer, size_t size);
int persist_write_data(uint32_t key, const void *data, size_t size);
int32_t persist_delete(uint32_t key);

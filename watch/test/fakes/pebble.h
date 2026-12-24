// The few SDK calls persist_store.c makes, for the host tests: storage in memory that can fail
// (persist_store_host.c).
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define APP_LOG_LEVEL_ERROR 1
#define APP_LOG_LEVEL_INFO 100
#define E_DOES_NOT_EXIST -9
// Prints nothing, but the compiler checks the format.
#define APP_LOG(level, ...) ((void)(level), (void)sizeof(printf(__VA_ARGS__)))

bool persist_exists(uint32_t key);
int persist_read_data(uint32_t key, void *buffer, size_t size);
int persist_write_data(uint32_t key, const void *data, size_t size);
int32_t persist_delete(uint32_t key);

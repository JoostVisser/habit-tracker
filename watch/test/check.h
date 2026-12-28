// Minimal checks for the host tests: a failure prints its line and the test ends non-zero.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int checks_failed;

#define CHECK(condition)                                             \
  do {                                                               \
    if (!(condition)) {                                              \
      printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition); \
      checks_failed++;                                               \
    }                                                                \
  } while (0)

#define CHECK_INT(actual, expected)                                                   \
  do {                                                                                \
    long a_ = (long)(actual), e_ = (long)(expected);                                  \
    if (a_ != e_) {                                                                   \
      printf("%s:%d: %s is %ld, not %ld\n", __FILE__, __LINE__, #actual, a_, e_);     \
      checks_failed++;                                                                \
    }                                                                                 \
  } while (0)

#define CHECK_STR(actual, expected)                                                     \
  do {                                                                                  \
    if (strcmp((actual), (expected)) != 0) {                                            \
      printf("%s:%d: %s is \"%s\", not \"%s\"\n", __FILE__, __LINE__, #actual, (actual), \
             (expected));                                                               \
      checks_failed++;                                                                  \
    }                                                                                   \
  } while (0)

static inline int checks_done(const char *name) {
  printf("%s: %s\n", name, checks_failed ? "FAILED" : "ok");
  return checks_failed ? 1 : 0;
}

// FNV-1a over numbers: many positions in one, to compare with what an earlier build gave.
#define HASH_START 2166136261u
static inline uint32_t hash_number(uint32_t hash, int32_t number) {
  for (int i = 0; i < 4; i++) hash = (hash ^ ((uint32_t)number >> 8 * i & 255)) * 16777619u;
  return hash;
}

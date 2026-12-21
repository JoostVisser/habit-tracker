// Called from JavaScript as Natives.*: the app heap, for the HZ1 log lines.
#include <pebble.h>

uint32_t heap_free(void) {
  return heap_bytes_free();
}

uint32_t heap_used(void) {
  return heap_bytes_used();
}

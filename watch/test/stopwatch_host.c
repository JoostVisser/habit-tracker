#include "check.h"
#include "stopwatch.h"

int main(void) {
  Stopwatch watch = stopwatch_start(100, 950);
  CHECK_INT(stopwatch_read(&watch, 100, 983), 33);
  CHECK_INT(stopwatch_read(&watch, 101, 16), 66);
  CHECK_INT(stopwatch_read(&watch, 101, 16), 66);

  // The seconds step late, then early: the emulator's jumps.
  watch = stopwatch_start(100, 980);
  CHECK_INT(stopwatch_read(&watch, 100, 14), 34);
  CHECK_INT(stopwatch_read(&watch, 101, 48), 68);
  watch = stopwatch_start(100, 900);
  CHECK_INT(stopwatch_read(&watch, 101, 934), 34);
  CHECK_INT(stopwatch_read(&watch, 101, 968), 68);

  // A real pause.
  watch = stopwatch_start(100, 500);
  CHECK_INT(stopwatch_read(&watch, 103, 600), 3100);
  return checks_done("stopwatch");
}

// The whole app on this computer: main.c, compiled with `main` renamed to `app_main`, on a fake of
// the SDK. A test presses buttons, sends messages and moves the clock, and looks at what the app
// shows, buzzes and leaves in the app menu. The fake follows the SDK's documentation; what it can't
// do ends the program. Every run needs a new process: the app's variables start only once.
#pragma once
#include <pebble.h>

#include "layout.h"
#include "metrics.h"
#include "month.h"
#include "overview.h"

int app_main(void);

// What the user does while the app is open; set it before `app_main`. The app closes after it.
extern void (*app_scenario)(void);
extern bool app_opened; // its window has been on screen
extern bool app_open;   // and still is

void button_down(ButtonId button);
// Buttons that are down stay down while the time passes.
void wait_ms(uint32_t ms);
void button_up(ButtonId button);
void hold(ButtonId button, uint32_t ms);
// A quick one, of 40 ms.
void press(ButtonId button);

// A finger on the screen. Nothing comes of it unless the app listens to touch, and it still does while
// its window slides away.
void touch_down(int x, int y);
void touch_move(int x, int y);
// Reported at (0, 0), as the firmware can do.
void touch_up(void);
// A quick one, of 100 ms.
void tap(int x, int y);
extern bool touch_ignored;  // set it: the touches don't count as navigation
extern bool touch_listened; // the app has listened to touch
// A notification covers the app; from then on the touches are its own.
void lose_focus(void);
// It starts to slide away, and it is gone.
void uncover(void);
void regain_focus(void);

// Jumps to a time on a calendar day (a day number). Timers don't notice.
void set_clock(int32_t date, int hour, int minute, int second);

// A message from the phone, field by field.
void add_text(uint32_t key, const char *text);
// An integer of 1, 2 or 4 bytes.
void add_number(uint32_t key, TupleType type, int bytes, int64_t value);
void add_field(uint32_t key, TupleType type, const void *value, size_t length);
// Of the fields so far.
int message_size(void);
void send_message(void);

// What the app sent to the phone.
typedef struct {
  int count; // since the start
  int size;  // of the last one, in bytes
  bool busy; // set it: the last one is still on its way, so the next can't be made
} Sent;
extern Sent sent;
// A field of the last one, or NULL.
const Tuple *sent_field(uint32_t key);

typedef enum { NOTHING, LIST, OPENING, MONTH, STORAGE_ERROR } View; // OPENING: closing too

// The last frame that was drawn. A change that isn't followed by a redraw doesn't get here.
typedef struct {
  const Metrics *metrics; // what it was drawn with
  View view;
  int frames; // drawn since the start
  const char *notice; // "" for none
  int row; // the selected habit's; NO_ROW when no header shows it and it is out of view
  Overview overview;
  Frame list;    // not in MONTH
  bool hopping;  // a dot in the list's header is off its place
  Month month;   // not in LIST
  Month month_before; // in MONTH: the one that slides away, or slid away last
  bool earlier; // in MONTH: that slide goes to an earlier month
  int progress; // of PROGRESS_ONE: from the list to the month in OPENING, of the slide in MONTH
} Shown;
extern Shown shown;

typedef struct {
  int started;      // since the app's start
  bool running;
  char pattern[40]; // the last one's parts in ms, "100 100 100"
  int writes;       // the writes to storage before it
} Buzzed;
extern Buzzed buzzed;
extern bool quiet_time;
extern PreferredContentSize text_size; // "Default" at first: Large on the Round 2

// The test file, which has the storage, tells how many writes were done.
int writes_done(void);

typedef struct {
  char text[16];
  time_t expires; // 0 for never
} MenuText;

typedef struct {
  int updates;
  int count;
  MenuText texts[2];
} AppMenu;
extern AppMenu app_menu;

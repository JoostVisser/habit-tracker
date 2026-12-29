# 0016: Touch from raw events

- Status: accepted
- Date: 2026-12-29

## Decision

The watch app subscribes to the raw touch events and works out taps, long presses, drags and swipes
itself, in a module without SDK calls (`gesture`).

## Why

- There is no recognizer for a long press, so raw events and a timer are needed anyway.
- One subscription and one timer are easy to end when a button, a message or a notification comes in
  between, so that no touch changes a day by accident.
- The gestures are tested on a computer, with every distance and time.

## Rejected

- The firmware's touch navigation (`app_touch_navigation_enable`): it turns touches into button
  presses, so a tap anywhere would be Select, which checks in the selected habit.
- The SDK's gesture recognizers: a window can attach them once it opts out of the system's own with
  `window_set_touch_bridge_disabled()`, but there are only a tap, a pan and a swipe. The long press would
  still need the raw events and the timer, beside them.

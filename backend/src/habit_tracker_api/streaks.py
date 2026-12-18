"""Streaks and day levels from check-ins: pure functions, no database.

A check-in is a (day, stored level) pair. Levels are read capped at the habit's maxLevel,
and a capped level of 1 or more keeps a streak going (ADR 0006). "Today" is the client's
date (ADR 0005); the cases in tests/streak_cases.json pin the rule down.
"""

import datetime as dt
from collections.abc import Iterable

type CheckIns = Iterable[tuple[dt.date, int]]


def capped(level: int, max_level: int) -> int:
    """A stored level as read: never above maxLevel, which may have been lowered since."""
    return min(level, max_level)


def dense_levels(
    check_ins: CheckIns, max_level: int, today: dt.date, days: int
) -> list[int]:
    """The capped levels of the `days` days ending at `today`, oldest first; 0 without a check-in."""
    first = today - dt.timedelta(days=days - 1)
    levels = [0] * days
    for day, level in check_ins:
        if first <= day <= today:
            levels[(day - first).days] = capped(level, max_level)
    return levels


def current_streak(check_ins: CheckIns, max_level: int, today: dt.date) -> int:
    """Consecutive done days ending today, or ending yesterday while today is still open."""
    done = {
        day
        for day, level in check_ins
        if day <= today and capped(level, max_level) >= 1
    }
    day = today
    if day not in done:  # today is still open: count back from yesterday
        if day == dt.date.min:
            return 0
        day -= dt.timedelta(days=1)
    streak = 0
    while day in done:
        streak += 1
        if day == dt.date.min:
            break
        day -= dt.timedelta(days=1)
    return streak

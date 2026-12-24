"""The streak cases of streak_cases.json, which the watch app's tests run a copy of."""

import datetime as dt
import json
from pathlib import Path
from typing import TypedDict


class CheckInCase(TypedDict):
    date: str
    level: int


class StreakCase(TypedDict):
    name: str
    today: str
    maxLevel: int
    checkIns: list[CheckInCase]
    streak: int
    longestStreak: int


def _load() -> list[StreakCase]:
    path = Path(__file__).with_name("streak_cases.json")
    cases: list[StreakCase] = json.loads(path.read_text())["cases"]
    return cases


STREAK_CASES = _load()
CASE_IDS = [case["name"] for case in STREAK_CASES]


def case_check_ins(case: StreakCase) -> list[tuple[dt.date, int]]:
    """The case's check-ins as (day, level) pairs."""
    return [(dt.date.fromisoformat(c["date"]), c["level"]) for c in case["checkIns"]]

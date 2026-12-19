"""The streak rule, from the language-neutral cases in streak_cases.json."""

import datetime as dt

import pytest

from habit_tracker_api.streaks import (
    capped,
    current_streak,
    dense_levels,
    longest_streak,
)
from tests.streak_cases import CASE_IDS, STREAK_CASES, StreakCase, case_check_ins


def test_streak_case_names() -> None:
    """pytest would quietly number duplicate names; "date" is the old name of today."""
    assert len(set(CASE_IDS)) == len(CASE_IDS) == 20
    assert [name for name in CASE_IDS if "date" in name] == []


@pytest.mark.parametrize("case", STREAK_CASES, ids=CASE_IDS)
def test_streak_case(case: StreakCase) -> None:
    today = dt.date.fromisoformat(case["today"])

    assert (
        current_streak(case_check_ins(case), case["maxLevel"], today) == case["streak"]
    )


@pytest.mark.parametrize("case", STREAK_CASES, ids=CASE_IDS)
def test_longest_streak_case(case: StreakCase) -> None:
    today = dt.date.fromisoformat(case["today"])

    assert (
        longest_streak(case_check_ins(case), case["maxLevel"], today)
        == case["longestStreak"]
    )


def test_longest_streak_on_the_first_date_without_check_in() -> None:
    assert longest_streak([], 1, dt.date.min) == 0


def test_capped() -> None:
    assert [capped(level, 2) for level in (0, 1, 2, 3)] == [0, 1, 2, 2]


def test_dense_levels_oldest_first_and_capped() -> None:
    check_ins = [
        (dt.date(2026, 12, 18), 3),
        (dt.date(2026, 12, 15), 1),
        (dt.date(2026, 12, 19), 1),  # after today: outside the window
        (dt.date(2026, 12, 10), 1),  # before the window
    ]

    levels = dense_levels(check_ins, 2, dt.date(2026, 12, 18), 4)

    assert levels == [1, 0, 0, 2]


def test_streak_on_the_first_date_without_check_in() -> None:
    assert current_streak([], 1, dt.date.min) == 0


def test_streak_stops_at_the_first_date() -> None:
    first = dt.date.min
    check_ins = [(first, 1), (first + dt.timedelta(days=1), 1)]

    assert current_streak(check_ins, 1, first + dt.timedelta(days=1)) == 2

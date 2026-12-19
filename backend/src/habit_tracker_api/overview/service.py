import datetime as dt
from itertools import groupby

from sqlalchemy import and_, select
from sqlalchemy.orm import Session

from habit_tracker_api import streaks
from habit_tracker_api.clock import check_not_future
from habit_tracker_api.errors import UnprocessableError
from habit_tracker_api.habits.service import is_active
from habit_tracker_api.models import CheckIn, Habit
from habit_tracker_api.overview.schemas import HabitOverview, Overview


def overview(
    session: Session, today: dt.date, days: int, server_today: dt.date
) -> Overview:
    """The active habits in display order, each with its levels of the `days` days ending
    at `today` and its current streak."""
    # The window and the day before it must exist: date.min minus a day overflows.
    if (today - dt.date.min).days < days:
        raise UnprocessableError(f"today ({today}) is too early for {days} days.")
    check_not_future(today, server_today, "today")
    # ONE SELECT: sqlite3 starts no transaction for reads, so a second query could see a
    # PUT or PATCH the first didn't. Plain columns, not Habit entities: an object already
    # in the session isn't refreshed from the row. The CheckIn conditions are in the ON
    # clause, so habits without check-ins still get a row. No lower date bound on purpose:
    # the streak can run back past the window, so it needs the whole history.
    query = (
        select(
            Habit.id,
            Habit.name,
            Habit.max_level,
            Habit.color,
            CheckIn.check_in_date,
            CheckIn.level,
        )
        .outerjoin(
            CheckIn,
            and_(
                CheckIn.habit_id == Habit.id,
                CheckIn.check_in_date <= today,
                CheckIn.level > 0,
            ),
        )
        .where(is_active)
        .order_by(Habit.display_order, Habit.created_at, Habit.id)
    )
    habits: list[HabitOverview] = []
    for (habit_id, name, max_level, color), rows in groupby(
        session.execute(query), key=lambda row: row[:4]
    ):
        # The outer join gives one row of NULLs for a habit without check-ins.
        check_ins = [
            (day, level)
            for *_, day, level in rows
            if day is not None  # pyright: ignore[reportUnnecessaryComparison]
        ]
        levels = streaks.dense_levels(check_ins, max_level, today, days)
        habits.append(
            HabitOverview(
                id=habit_id,
                name=name,
                max_level=max_level,
                color=color,
                level=levels[-1],
                levels=levels,
                current_streak=streaks.current_streak(check_ins, max_level, today),
            )
        )
    return Overview(today=today, days=days, habits=habits)

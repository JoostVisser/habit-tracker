import datetime as dt

from sqlalchemy import and_, select
from sqlalchemy.orm import Session

from habit_tracker_api import streaks
from habit_tracker_api.clock import check_not_future
from habit_tracker_api.detail.schemas import DetailHabit, DetailStats, HabitDetail
from habit_tracker_api.errors import NotFoundError, UnprocessableError
from habit_tracker_api.models import CheckIn, Habit

MAX_DAYS = 366


def habit_detail(
    session: Session,
    habit_id: int,
    today: dt.date,
    start: dt.date,
    end: dt.date,
    server_today: dt.date,
) -> HabitDetail:
    """One habit, archived too, with its levels from start to end and its streaks up to
    `today`."""
    # ONE SELECT, as in the overview: the habit and its levels from one snapshot. The
    # CheckIn conditions are in the ON clause, so a habit without check-ins still gets a
    # row. No date bound: the longest streak needs the whole history, and the range may
    # run past today.
    query = (
        select(
            Habit.id,
            Habit.name,
            Habit.max_level,
            Habit.color,
            Habit.archived_at,
            CheckIn.check_in_date,
            CheckIn.level,
        )
        .outerjoin(CheckIn, and_(CheckIn.habit_id == Habit.id, CheckIn.level > 0))
        .where(Habit.id == habit_id)
    )
    rows = session.execute(query).all()
    if not rows:
        raise NotFoundError(f"Habit {habit_id} not found.")
    check_not_future(today, server_today)
    if start > end:
        raise UnprocessableError(f"from ({start}) is after to ({end}).")
    # Checked before dense_levels, which would build a list of every day asked.
    days = (end - start).days + 1
    if days > MAX_DAYS:
        raise UnprocessableError(
            f"The range from {start} to {end} is {days} days; at most {MAX_DAYS}."
        )

    _, name, max_level, color, archived_at, _, _ = rows[0]
    # The outer join gives one row of NULLs for a habit without check-ins.
    check_ins = [
        (day, level)
        for *_, day, level in rows
        if day is not None  # pyright: ignore[reportUnnecessaryComparison]
    ]
    return HabitDetail(
        today=today,
        start=start,
        end=end,
        habit=DetailHabit(
            id=habit_id,
            name=name,
            max_level=max_level,
            color=color,
            archived_at=archived_at,
        ),
        stats=DetailStats(
            current_streak=streaks.current_streak(check_ins, max_level, today),
            longest_streak=streaks.longest_streak(check_ins, max_level, today),
        ),
        levels=streaks.dense_levels(check_ins, max_level, end, days),
    )

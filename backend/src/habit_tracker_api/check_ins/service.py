import datetime as dt

from sqlalchemy import func, select
from sqlalchemy.dialects.sqlite import insert
from sqlalchemy.orm import Session

from habit_tracker_api import streaks
from habit_tracker_api.check_ins.schemas import CheckInRead
from habit_tracker_api.errors import UnprocessableError
from habit_tracker_api.habits.service import get_habit
from habit_tracker_api.models import CheckIn, Habit


def set_check_in(
    session: Session, habit_id: int, day: dt.date, level: int, server_today: dt.date
) -> CheckInRead:
    """Store the level for the day (0 undoes it, keeping the row); returns what was stored.

    The day may be at most one day after the server's UTC date: a client's date is never
    further ahead, whatever its time zone (ADR 0005).
    """
    habit = get_habit(session, habit_id)
    if habit.archived_at is not None:
        raise UnprocessableError(f"Habit {habit_id} is archived.")
    latest = server_today + dt.timedelta(days=1)
    if day > latest:
        raise UnprocessableError(
            f"{day} is in the future (the latest day allowed is {latest})."
        )
    if level > habit.max_level:
        raise UnprocessableError(
            f"Level {level} is above the habit's maxLevel ({habit.max_level})."
        )

    # One statement, so two PUTs at once can't both insert. Stored as sent: reads cap
    # it at max_level. A core upsert skips onupdate, so it sets updated_at itself.
    stmt = insert(CheckIn).values(habit_id=habit_id, check_in_date=day, level=level)
    stmt = stmt.on_conflict_do_update(
        index_elements=[CheckIn.habit_id, CheckIn.check_in_date],
        set_={"level": stmt.excluded.level, "updated_at": func.now()},
    )
    _ = session.execute(stmt)
    session.commit()
    return CheckInRead(date=day, level=level)


def list_check_ins(
    session: Session, habit_id: int, start: dt.date, end: dt.date
) -> list[CheckInRead]:
    """The check-ins from start to end, both included, ascending, capped; level 0 left out.

    Archived habits too.
    """
    _ = get_habit(session, habit_id)
    if start > end:
        raise UnprocessableError(f"from ({start}) is after to ({end}).")

    # One SELECT, so max_level and the levels come from one snapshot (see overview/service.py).
    query = (
        select(CheckIn.check_in_date, CheckIn.level, Habit.max_level)
        .join(Habit, CheckIn.habit_id == Habit.id)
        .where(
            CheckIn.habit_id == habit_id,
            CheckIn.level > 0,
            CheckIn.check_in_date.between(start, end),
        )
        .order_by(CheckIn.check_in_date)
    )
    return [
        CheckInRead(date=day, level=streaks.capped(level, max_level))
        for day, level, max_level in session.execute(query)
    ]

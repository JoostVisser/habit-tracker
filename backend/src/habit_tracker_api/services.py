# services.py
import datetime as dt
from collections import Counter
from collections.abc import Iterable, Sequence
from itertools import groupby

from sqlalchemy import and_, case, func, select
from sqlalchemy.dialects.sqlite import insert
from sqlalchemy.orm import Session

from habit_tracker_api import streaks
from habit_tracker_api.errors import NotFoundError, UnprocessableError
from habit_tracker_api.models import CheckIn, Color, Habit
from habit_tracker_api.schemas import (
    CheckInRead,
    HabitCreate,
    HabitOverview,
    HabitStatus,
    HabitUpdate,
    Overview,
)

is_active = Habit.archived_at.is_(None)
is_archived = Habit.archived_at.is_not(None)


def create_habit(session: Session, data: HabitCreate) -> Habit:
    """Creates a new habit inside the database"""

    colors = session.scalars(select(Habit.color).where(is_active))
    new_color = data.color or _least_used_color(colors)

    # Store new habit
    habit = Habit(
        name=data.name,
        max_level=data.max_level,
        color=new_color,
        display_order=_next_display_order(session),
    )
    session.add(habit)
    session.commit()
    return habit


def list_habits(
    session: Session, *, status: HabitStatus = HabitStatus.ACTIVE
) -> Sequence[Habit]:
    """The active habits in display order, the archived ones most recently archived
    first, or all: the active ones followed by the archived ones."""
    by_display = (Habit.display_order, Habit.created_at, Habit.id)
    by_archiving = (Habit.archived_at.desc(), Habit.id.desc())
    query = select(Habit)
    match status:
        case HabitStatus.ACTIVE:
            query = query.where(is_active).order_by(*by_display)
        case HabitStatus.ARCHIVED:
            query = query.where(is_archived).order_by(*by_archiving)
        case HabitStatus.ALL:
            # One SELECT, so a habit (un)archived meanwhile is listed exactly once.
            # The CASEs are NULL for archived habits, which leaves them to by_archiving.
            query = query.order_by(
                is_archived,
                *(case((is_active, column)) for column in by_display),
                *by_archiving,
            )
    return session.scalars(query).all()


def get_habit(session: Session, habit_id: int) -> Habit:
    """A habit by id, archived ones too."""
    habit = session.get(Habit, habit_id)
    if habit is None:
        raise NotFoundError(f"Habit {habit_id} not found.")
    return habit


def update_habit(session: Session, habit_id: int, data: HabitUpdate) -> Habit:
    """Change the given fields; archiving keeps the position, unarchiving moves to the end."""
    habit = get_habit(session, habit_id)

    if data.name is not None:
        habit.name = data.name
    if data.max_level is not None:
        habit.max_level = data.max_level
    if data.color is not None:
        habit.color = data.color
    if data.archived and habit.archived_at is None:
        habit.archived_at = func.now()
    elif data.archived is False and habit.archived_at is not None:
        # Read the end of the order before clearing archived_at: the query autoflushes,
        # and the habit would count itself.
        habit.display_order = _next_display_order(session)
        habit.archived_at = None

    session.commit()
    return habit


def reorder_habits(session: Session, habit_ids: list[int]) -> Sequence[Habit]:
    """Renumber the active habits 0..n-1 in the given order, which must hold each active id once."""
    habits = {
        habit.id: habit for habit in session.scalars(select(Habit).where(is_active))
    }
    duplicates = sorted(id for id, count in Counter(habit_ids).items() if count > 1)
    missing = sorted(habits.keys() - set(habit_ids))
    unexpected = sorted(set(habit_ids) - habits.keys())
    problems = [
        f"{label}: {', '.join(map(str, ids))}"
        for label, ids in (
            ("duplicate", duplicates),
            ("missing", missing),
            ("not active habits", unexpected),
        )
        if ids
    ]
    if problems:
        raise UnprocessableError(
            f"The order must hold each active habit id once ({'; '.join(problems)})."
        )

    for position, habit_id in enumerate(habit_ids):
        habits[habit_id].display_order = position
    session.commit()
    return list_habits(session)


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

    # One SELECT, so max_level and the levels come from one snapshot (see overview).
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


def overview(session: Session, today: dt.date, days: int) -> Overview:
    """The active habits in display order, each with its levels of the `days` days ending
    at `today` and its current streak."""
    # The window and the day before it must exist: date.min minus a day overflows.
    if (today - dt.date.min).days < days:
        raise UnprocessableError(f"date ({today}) is too early for {days} days.")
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
    return Overview(date=today, days=days, habits=habits)


def _next_display_order(session: Session) -> int:
    """One past the highest active display_order: the end of the list."""
    highest = session.scalar(select(func.max(Habit.display_order)).where(is_active))
    return 0 if highest is None else highest + 1


def _least_used_color(used: Iterable[Color]) -> Color:
    counts = Counter(used)
    return min(Color, key=lambda c: counts[c])

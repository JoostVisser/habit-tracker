# services.py
from collections import Counter
from collections.abc import Iterable, Sequence

from sqlalchemy import case, func, select
from sqlalchemy.orm import Session

from habit_tracker_api.errors import NotFoundError, UnprocessableError
from habit_tracker_api.models import Color, Habit
from habit_tracker_api.schemas import HabitCreate, HabitStatus, HabitUpdate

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


def _next_display_order(session: Session) -> int:
    """One past the highest active display_order: the end of the list."""
    highest = session.scalar(select(func.max(Habit.display_order)).where(is_active))
    return 0 if highest is None else highest + 1


def _least_used_color(used: Iterable[Color]) -> Color:
    counts = Counter(used)
    return min(Color, key=lambda c: counts[c])

# services.py
from collections import Counter
from collections.abc import Iterable

from sqlalchemy import func, select
from sqlalchemy.orm import Session

from habit_tracker_api.errors import NotFoundError
from habit_tracker_api.models import Color, Habit
from habit_tracker_api.schemas import HabitCreate, HabitUpdate

is_active = Habit.archived_at.is_(None)


def create_habit(session: Session, data: HabitCreate) -> Habit:
    """Creates a new habit inside the database"""

    highest_active_display_order = session.scalar(
        select(func.max(Habit.display_order)).where(is_active)
    )
    new_display_order = (
        0 if highest_active_display_order is None else highest_active_display_order + 1
    )

    colors = session.scalars(select(Habit.color).where(is_active))
    new_color = data.color or _least_used_color(colors)

    # Store new habit
    habit = Habit(
        name=data.name,
        max_level=data.max_level,
        color=new_color,
        display_order=new_display_order,
    )
    session.add(habit)
    session.commit()
    return habit


def update_habit(habit_id: int, session: Session, data: HabitUpdate) -> Habit:
    habit = session.scalar(select(Habit).where(Habit.id == habit_id))

    if habit is None:
        raise NotFoundError(f"Habit {habit_id} not found.")

    if data.name is not None:
        habit.name = data.name
    if data.max_level is not None:
        habit.max_level = data.max_level
    if data.color is not None:
        habit.color = data.color
    if data.archived is not None:
        habit.archived_at = func.now() if data.archived else None

    session.commit()
    return habit


def _least_used_color(used: Iterable[Color]) -> Color:
    counts = Counter(used)
    return min(Color, key=lambda c: counts[c])

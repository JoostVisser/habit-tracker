from datetime import datetime

from sqlalchemy.orm import Session

from habit_tracker_api.models import Color, Habit


def make_habit(
    session: Session,
    *,
    name: str = "Habit",
    max_level: int = 1,
    color: Color = Color.RED,
    display_order: int = 0,
    archived_at: datetime | None = None,
) -> Habit:
    habit = Habit(
        name=name,
        max_level=max_level,
        color=color,
        display_order=display_order,
        archived_at=archived_at,
    )
    session.add(habit)
    session.commit()
    return habit

from datetime import date, datetime

from sqlalchemy.orm import Session

from habit_tracker_api.models import CheckIn, Color, Habit

SERVER_TODAY = date(2026, 12, 18)  # the server's UTC date in tests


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


def make_check_in(
    session: Session,
    habit: Habit,
    day: date,
    level: int = 1,
    *,
    created_at: datetime | None = None,
    updated_at: datetime | None = None,
) -> CheckIn:
    """A stored check-in; any level, even above the habit's maxLevel."""
    check_in = CheckIn(habit_id=habit.id, check_in_date=day, level=level)
    if created_at is not None:
        check_in.created_at = created_at
    if updated_at is not None:
        check_in.updated_at = updated_at
    session.add(check_in)
    session.commit()
    return check_in

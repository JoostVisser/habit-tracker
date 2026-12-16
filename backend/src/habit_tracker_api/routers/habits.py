from fastapi import APIRouter, status

from habit_tracker_api import services
from habit_tracker_api.db import SessionDep
from habit_tracker_api.schemas import HabitCreate, HabitRead, HabitUpdate

router = APIRouter(prefix="/habits", tags=["habits"])


@router.post("", status_code=status.HTTP_201_CREATED)
def create_habit(body: HabitCreate, session: SessionDep) -> HabitRead:
    """Create a habit at the end of the list. Without a color, it gets the least-used one."""
    # Store new habit
    habit = services.create_habit(session, body)

    # Return new habit
    return HabitRead.model_validate(habit)


@router.patch(
    "/{habit_id}",
    status_code=status.HTTP_200_OK,
    responses={404: {"description": "Habit not found"}},
)
def update_habit(habit_id: int, body: HabitUpdate, session: SessionDep) -> HabitRead:
    """Updates an existing habit."""
    habit = services.update_habit(habit_id, session, body)
    return HabitRead.model_validate(habit)

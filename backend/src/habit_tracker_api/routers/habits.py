from fastapi import APIRouter, status

from habit_tracker_api import services
from habit_tracker_api.db import SessionDep
from habit_tracker_api.schemas import HabitCreate, HabitRead, HabitUpdate, Problem

router = APIRouter(prefix="/habits", tags=["habits"])


@router.get("")
def list_habits(session: SessionDep) -> list[HabitRead]:
    """List the active habits, in display order."""
    return [HabitRead.model_validate(habit) for habit in services.list_habits(session)]


@router.post("", status_code=status.HTTP_201_CREATED)
def create_habit(body: HabitCreate, session: SessionDep) -> HabitRead:
    """Create a habit at the end of the list. Without a color, it gets the least-used one."""
    # Store new habit
    habit = services.create_habit(session, body)

    # Return new habit
    return HabitRead.model_validate(habit)


@router.put(
    "/order",
    responses={
        422: {"model": Problem, "description": "Not exactly the active habit ids"}
    },
)
def reorder_habits(body: list[int], session: SessionDep) -> list[HabitRead]:
    """Replace the order with a list of exactly the active habit ids; returns them in that order."""
    habits = services.reorder_habits(session, body)
    return [HabitRead.model_validate(habit) for habit in habits]


@router.get(
    "/{habit_id}",
    responses={404: {"model": Problem, "description": "Habit not found"}},
)
def get_habit(habit_id: int, session: SessionDep) -> HabitRead:
    """Get a habit, archived ones too."""
    return HabitRead.model_validate(services.get_habit(session, habit_id))


@router.patch(
    "/{habit_id}",
    status_code=status.HTTP_200_OK,
    responses={404: {"model": Problem, "description": "Habit not found"}},
)
def update_habit(habit_id: int, body: HabitUpdate, session: SessionDep) -> HabitRead:
    """Updates an existing habit."""
    habit = services.update_habit(habit_id, session, body)
    return HabitRead.model_validate(habit)

from typing import Annotated

from fastapi import APIRouter, Body, Query, status
from fastapi.openapi.models import Example

from habit_tracker_api.db import SessionDep
from habit_tracker_api.habits import service
from habit_tracker_api.habits.schemas import (
    HabitCreate,
    HabitRead,
    HabitStatus,
    HabitUpdate,
)
from habit_tracker_api.schemas import Problem

router = APIRouter(prefix="/habits", tags=["habits"])

UPDATE_EXAMPLES: dict[str, Example] = {
    "rename": {"summary": "Rename", "value": {"name": "Read 20 pages"}},
    "archive": {"summary": "Archive", "value": {"archived": True}},
    "unarchive": {"summary": "Unarchive", "value": {"archived": False}},
    "color": {"summary": "Change color", "value": {"color": "green"}},
}


@router.get("")
def list_habits(
    session: SessionDep,
    habit_status: Annotated[
        HabitStatus,
        Query(alias="status", description="Which habits to list."),
    ] = HabitStatus.ACTIVE,
) -> list[HabitRead]:
    """List the habits: the active ones in display order (the default), the archived ones
    most recently archived first, or all: active, then archived."""
    habits = service.list_habits(session, status=habit_status)
    return [HabitRead.model_validate(habit) for habit in habits]


@router.post("", status_code=status.HTTP_201_CREATED)
def create_habit(body: HabitCreate, session: SessionDep) -> HabitRead:
    """Create a habit at the end of the list. Without a color, it gets the least-used one."""
    # Store new habit
    habit = service.create_habit(session, body)

    # Return new habit
    return HabitRead.model_validate(habit)


@router.put(
    "/order",
    responses={
        422: {"model": Problem, "description": "Not exactly the active habit ids"}
    },
)
def reorder_habits(
    body: Annotated[list[int], Body(examples=[[3, 1, 2]])], session: SessionDep
) -> list[HabitRead]:
    """Replace the order with a list of exactly the active habit ids; returns them in that order."""
    habits = service.reorder_habits(session, body)
    return [HabitRead.model_validate(habit) for habit in habits]


@router.get(
    "/{habit_id}",
    responses={404: {"model": Problem, "description": "Habit not found"}},
)
def get_habit(habit_id: int, session: SessionDep) -> HabitRead:
    """Get a habit, archived ones too."""
    return HabitRead.model_validate(service.get_habit(session, habit_id))


@router.patch(
    "/{habit_id}",
    status_code=status.HTTP_200_OK,
    responses={404: {"model": Problem, "description": "Habit not found"}},
)
def update_habit(
    habit_id: int,
    body: Annotated[HabitUpdate, Body(openapi_examples=UPDATE_EXAMPLES)],
    session: SessionDep,
) -> HabitRead:
    """Change a habit's name, max level or color, or archive or unarchive it.

    Only the fields sent change. An archived habit keeps its position; an unarchived one
    goes to the end of the list.
    """
    habit = service.update_habit(session, habit_id, body)
    return HabitRead.model_validate(habit)

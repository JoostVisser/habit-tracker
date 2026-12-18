import datetime as dt
from typing import Annotated

from fastapi import APIRouter, Depends, Query

from habit_tracker_api.check_ins import service
from habit_tracker_api.check_ins.schemas import CheckInRead, CheckInUpdate
from habit_tracker_api.db import SessionDep
from habit_tracker_api.schemas import Problem

router = APIRouter(prefix="/habits/{habit_id}/check-ins", tags=["check-ins"])


def server_today() -> dt.date:
    """The server's UTC date; a dependency, so tests can fix it."""
    return dt.datetime.now(dt.UTC).date()


@router.put(
    "/{day}",
    responses={
        404: {"model": Problem, "description": "Habit not found"},
        422: {
            "model": Problem,
            "description": "Level above maxLevel, day too far ahead, or habit archived",
        },
    },
)
def set_check_in(
    habit_id: int,
    day: dt.date,
    body: CheckInUpdate,
    today: Annotated[dt.date, Depends(server_today)],
    session: SessionDep,
) -> CheckInRead:
    """Set the level for a day (0 undoes it); returns the stored check-in. The day may be at
    most one day after the server's UTC date."""
    return service.set_check_in(session, habit_id, day, body.level, today)


@router.get(
    "",
    responses={
        404: {"model": Problem, "description": "Habit not found"},
        422: {"model": Problem, "description": "from is after to"},
    },
)
def list_check_ins(
    habit_id: int,
    start: Annotated[dt.date, Query(alias="from", description="First day, included.")],
    end: Annotated[dt.date, Query(alias="to", description="Last day, included.")],
    session: SessionDep,
) -> list[CheckInRead]:
    """List a habit's check-ins from one day to another, oldest first, levels capped at
    maxLevel; days at level 0 are left out. Archived habits too."""
    return service.list_check_ins(session, habit_id, start, end)

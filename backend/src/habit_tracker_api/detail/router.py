import datetime as dt
from typing import Annotated

from fastapi import APIRouter, Depends, Header, Query, Response

from habit_tracker_api.clock import server_today
from habit_tracker_api.db import SessionDep
from habit_tracker_api.detail import service
from habit_tracker_api.detail.schemas import HabitDetail
from habit_tracker_api.etag import ETAG_HEADER, etag_response
from habit_tracker_api.schemas import Problem

router = APIRouter(tags=["views"])


@router.get(
    "/habits/{habit_id}/detail",
    response_model=HabitDetail,
    responses={
        200: {"headers": ETAG_HEADER},
        304: {
            "description": "Not modified: the ETag in If-None-Match still matches.",
            "headers": ETAG_HEADER,
        },
        404: {"model": Problem, "description": "Habit not found"},
        422: {
            "model": Problem,
            "description": "Invalid query, today in the future, from after to, or a range over 366 days",
        },
    },
)
def get_habit_detail(
    habit_id: int,
    today: Annotated[
        dt.date,
        Query(
            description=(
                "The client's today: its date, rolled over at 04:00. At most one day "
                "after the server's UTC date."
            )
        ),
    ],
    start: Annotated[
        dt.date, Query(alias="from", description="First day of levels, included.")
    ],
    end: Annotated[
        dt.date, Query(alias="to", description="Last day of levels, included.")
    ],
    server_date: Annotated[dt.date, Depends(server_today)],
    session: SessionDep,
    if_none_match: Annotated[str | None, Header()] = None,
) -> Response:
    """The detail screen: one habit, archived too, with its levels from `from` to `to`
    (at most 366 days) and its current and longest streak up to `today`. Send the last ETag
    in If-None-Match (or `*`) to get a `304` while nothing changed."""
    detail = service.habit_detail(session, habit_id, today, start, end, server_date)
    return etag_response(detail.model_dump_json(by_alias=True).encode(), if_none_match)

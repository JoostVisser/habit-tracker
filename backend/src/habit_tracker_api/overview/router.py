import datetime as dt
from typing import Annotated

from fastapi import APIRouter, Depends, Header, Query, Response

from habit_tracker_api.clock import MAX_DAYS, server_today
from habit_tracker_api.db import SessionDep
from habit_tracker_api.etag import VIEW_RESPONSES, etag_response
from habit_tracker_api.overview import service
from habit_tracker_api.overview.schemas import Overview
from habit_tracker_api.schemas import Problem

router = APIRouter(tags=["views"])


@router.get(
    "/overview",
    response_model=Overview,
    responses={
        **VIEW_RESPONSES,
        422: {
            "model": Problem,
            "description": "Invalid query, or today too early for the days asked or in the future",
        },
    },
)
def get_overview(
    today: Annotated[
        dt.date,
        Query(
            description=(
                "The client's today: its date, rolled over at 04:00. At most one day "
                "after the server's UTC date."
            )
        ),
    ],
    server_date: Annotated[dt.date, Depends(server_today)],
    session: SessionDep,
    days: Annotated[
        int,
        Query(
            ge=1, le=MAX_DAYS, description="How many days of levels, ending at today."
        ),
    ] = 7,
    if_none_match: Annotated[str | None, Header()] = None,
) -> Response:
    """The main screen: the active habits in display order, with their recent levels and
    current streak. Send the last ETag in If-None-Match (or `*`) to get a `304` while
    nothing changed."""
    body = (
        service.overview(session, today, days, server_date)
        .model_dump_json(by_alias=True)
        .encode()
    )
    return etag_response(body, if_none_match)

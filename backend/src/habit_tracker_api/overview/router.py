import datetime as dt
import hashlib
from typing import Annotated

from fastapi import APIRouter, Header, Query, Response

from habit_tracker_api.db import SessionDep
from habit_tracker_api.overview import service
from habit_tracker_api.overview.schemas import Overview
from habit_tracker_api.schemas import Problem

router = APIRouter(tags=["views"])

ETAG_HEADER = {
    "ETag": {
        "description": "A hash of the body; send it back in If-None-Match.",
        "schema": {"type": "string"},
    }
}


@router.get(
    "/overview",
    response_model=Overview,
    responses={
        200: {"headers": ETAG_HEADER},
        304: {
            "description": "Not modified: the ETag in If-None-Match still matches.",
            "headers": ETAG_HEADER,
        },
        422: {
            "model": Problem,
            "description": "Invalid query, or date too early for the days asked",
        },
    },
)
def get_overview(
    date: Annotated[
        dt.date,
        Query(description="The client's today: its date, rolled over at 04:00."),
    ],
    session: SessionDep,
    days: Annotated[
        int, Query(ge=1, le=366, description="How many days of levels, ending at date.")
    ] = 7,
    if_none_match: Annotated[str | None, Header()] = None,
) -> Response:
    """The main screen: the active habits in display order, with their recent levels and
    current streak. Send the last ETag in If-None-Match (or `*`) to get a `304` while
    nothing changed."""
    body = service.overview(session, date, days).model_dump_json(by_alias=True).encode()
    # A hash of the exact bytes sent: the body holds no timestamps, so the same data
    # always gives the same ETag.
    etag = f'"{hashlib.sha256(body).hexdigest()}"'
    if if_none_match is not None and _matches(etag, if_none_match):
        return Response(status_code=304, headers={"ETag": etag})
    return Response(body, media_type="application/json", headers={"ETag": etag})


def _matches(etag: str, if_none_match: str) -> bool:
    """Whether an If-None-Match header matches: `*`, or one of its ETags, a weak one (W/)
    compared as strong (RFC 9110). The overview always exists, so `*` always matches."""
    tags = {tag.strip().removeprefix("W/") for tag in if_none_match.split(",")}
    return "*" in tags or etag in tags

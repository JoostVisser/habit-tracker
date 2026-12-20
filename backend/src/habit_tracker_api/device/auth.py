from typing import Annotated

from fastapi import Depends
from fastapi.security import HTTPAuthorizationCredentials, HTTPBearer

from habit_tracker_api.db import SessionDep
from habit_tracker_api.device import service
from habit_tracker_api.errors import UnauthorizedError
from habit_tracker_api.models import Device

bearer = HTTPBearer(
    auto_error=False,
    description="A device token from `just backend device-create <name>`.",
)

INVALID = "Invalid or missing device token."


def require_device(
    credentials: Annotated[HTTPAuthorizationCredentials | None, Depends(bearer)],
    session: SessionDep,
) -> Device:
    if credentials is None:
        raise UnauthorizedError(INVALID)

    device = service.find_device_by_token(session, credentials.credentials)
    if device is None:
        raise UnauthorizedError(INVALID)
    return device

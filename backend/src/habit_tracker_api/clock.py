"""The server's date, and the rules for a client's days and ranges."""

import datetime as dt

from habit_tracker_api.errors import UnprocessableError

# The most days of levels a view returns.
MAX_DAYS = 366


def server_today() -> dt.date:
    """The server's UTC date; a dependency, so tests can fix it."""
    return dt.datetime.now(dt.UTC).date()


def check_not_future(day: dt.date, server_today: dt.date, name: str) -> None:
    """Refuse a client's day more than one day after the server's UTC date: a client's
    days are never further ahead, whatever its time zone (ADR 0005). `name` is the
    parameter the client sent it as."""
    latest = server_today + dt.timedelta(days=1)
    if day > latest:
        raise UnprocessableError(
            f"{name} ({day}) is in the future (the latest day allowed is {latest})."
        )


def check_range(start: dt.date, end: dt.date) -> None:
    """Refuse a range whose `from` is after its `to`."""
    if start > end:
        raise UnprocessableError(f"from ({start}) is after to ({end}).")

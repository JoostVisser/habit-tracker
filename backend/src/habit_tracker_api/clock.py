import datetime as dt

from habit_tracker_api.errors import UnprocessableError


def server_today() -> dt.date:
    """The server's UTC date; a dependency, so tests can fix it."""
    return dt.datetime.now(dt.UTC).date()


def check_not_future(day: dt.date, server_today: dt.date) -> None:
    """Refuse a client's day more than one day after the server's UTC date: a client's
    date is never further ahead, whatever its time zone (ADR 0005)."""
    latest = server_today + dt.timedelta(days=1)
    if day > latest:
        raise UnprocessableError(
            f"{day} is in the future (the latest day allowed is {latest})."
        )

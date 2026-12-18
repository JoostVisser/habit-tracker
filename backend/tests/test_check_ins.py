import datetime as dt

import pytest
from fastapi.testclient import TestClient
from sqlalchemy import select
from sqlalchemy.orm import Session

from habit_tracker_api.main import app
from habit_tracker_api.models import CheckIn, Color, Habit
from habit_tracker_api.routers.check_ins import server_today
from tests.assertions import assert_problem
from tests.factories import make_check_in, make_habit

TODAY = dt.date(2026, 12, 18)
ARCHIVED = dt.datetime(2026, 1, 1, tzinfo=dt.UTC)
OLD = dt.datetime(2026, 1, 1, tzinfo=dt.UTC)


@pytest.fixture(autouse=True)
def fixed_server_date(client: TestClient) -> None:
    """The server's UTC date is 2026-12-18."""
    _ = client  # its teardown clears the override
    app.dependency_overrides[server_today] = lambda: TODAY


def _rows(session: Session, habit: Habit) -> list[tuple[dt.date, int]]:
    session.expire_all()
    query = select(CheckIn.check_in_date, CheckIn.level).where(
        CheckIn.habit_id == habit.id
    )
    return [(day, level) for day, level in session.execute(query)]


def _overview_item(client: TestClient, habit: Habit, query: str) -> dict[str, object]:
    response = client.get(f"/overview?{query}")
    assert response.status_code == 200
    items: list[dict[str, object]] = response.json()["habits"]
    return next(item for item in items if item["id"] == habit.id)


def test_put_first_check_in(client: TestClient, session: Session) -> None:
    habit = make_habit(session, name="Read", max_level=2, color=Color.BLUE)

    response = client.put(f"/habits/{habit.id}/check-ins/2026-12-18", json={"level": 1})

    assert response.status_code == 200
    assert response.json() == {"date": "2026-12-18", "level": 1}
    assert _rows(session, habit) == [(TODAY, 1)]
    assert _overview_item(client, habit, "date=2026-12-18&days=3") == {
        "id": habit.id,
        "name": "Read",
        "maxLevel": 2,
        "color": "blue",
        "level": 1,
        "levels": [0, 0, 1],
        "currentStreak": 1,
    }


def test_put_overwrites_and_undoes(client: TestClient, session: Session) -> None:
    habit = make_habit(session, max_level=2)
    _ = make_check_in(session, habit, TODAY, 1, created_at=OLD, updated_at=OLD)
    url = f"/habits/{habit.id}/check-ins/2026-12-18"

    response = client.put(url, json={"level": 2})

    assert response.status_code == 200
    assert response.json() == {"date": "2026-12-18", "level": 2}
    assert _rows(session, habit) == [(TODAY, 2)]
    stored = session.scalars(select(CheckIn).where(CheckIn.habit_id == habit.id)).one()
    assert stored.created_at == OLD
    assert stored.updated_at > OLD

    again = client.put(url, json={"level": 2})

    assert again.status_code == 200
    assert again.json() == {"date": "2026-12-18", "level": 2}
    assert _rows(session, habit) == [(TODAY, 2)]

    undo = client.put(url, json={"level": 0})

    assert undo.status_code == 200
    assert undo.json() == {"date": "2026-12-18", "level": 0}
    assert _rows(session, habit) == [(TODAY, 0)]
    item = _overview_item(client, habit, "date=2026-12-18&days=3")
    assert (item["level"], item["levels"], item["currentStreak"]) == (0, [0, 0, 0], 0)


def test_put_allows_the_servers_tomorrow(client: TestClient, session: Session) -> None:
    habit = make_habit(session)

    response = client.put(f"/habits/{habit.id}/check-ins/2026-12-19", json={"level": 1})

    assert response.status_code == 200
    assert response.json() == {"date": "2026-12-19", "level": 1}
    assert _rows(session, habit) == [(dt.date(2026, 12, 19), 1)]
    assert _overview_item(client, habit, "date=2026-12-18")["level"] == 0
    tomorrow = _overview_item(client, habit, "date=2026-12-19")
    assert (tomorrow["level"], tomorrow["currentStreak"]) == (1, 1)


def test_put_past_day(client: TestClient, session: Session) -> None:
    habit = make_habit(session)

    response = client.put(f"/habits/{habit.id}/check-ins/2026-12-10", json={"level": 1})

    assert response.status_code == 200
    assert response.json() == {"date": "2026-12-10", "level": 1}
    assert _rows(session, habit) == [(dt.date(2026, 12, 10), 1)]
    item = _overview_item(client, habit, "date=2026-12-18")
    assert (item["level"], item["levels"], item["currentStreak"]) == (0, [0] * 7, 0)


@pytest.mark.parametrize(
    ("habit_id", "day", "level", "status", "detail"),
    [
        (None, "2026-12-18", 3, 422, "Level 3 is above the habit's maxLevel (2)."),
        (
            None,
            "2026-12-20",
            1,
            422,
            "2026-12-20 is in the future (the latest day allowed is 2026-12-19).",
        ),
        (999, "2026-12-18", 1, 404, "Habit 999 not found."),
    ],
    ids=["above-max", "future", "unknown-habit"],
)
def test_put_refused(
    client: TestClient,
    session: Session,
    habit_id: int | None,
    day: str,
    level: int,
    status: int,
    detail: str,
) -> None:
    habit = make_habit(session, max_level=2)

    response = client.put(
        f"/habits/{habit_id or habit.id}/check-ins/{day}", json={"level": level}
    )

    assert_problem(response, status)
    assert response.json()["detail"] == detail
    assert _rows(session, habit) == []


@pytest.mark.parametrize("level", [1, 2], ids=["valid-level", "level-above-max-too"])
def test_put_refused_on_archived_habit(
    client: TestClient, session: Session, level: int
) -> None:
    habit = make_habit(session, archived_at=ARCHIVED)

    # Day and level are both refused too: being archived is checked first.
    response = client.put(
        f"/habits/{habit.id}/check-ins/2026-12-20", json={"level": level}
    )

    assert_problem(response, 422)
    assert response.json()["detail"] == f"Habit {habit.id} is archived."
    assert _rows(session, habit) == []


@pytest.mark.parametrize(
    ("day", "body", "loc"),
    [
        ("2026-12-18", {"level": -1}, ["body", "level"]),
        ("2026-02-30", {"level": 1}, ["path", "day"]),
    ],
    ids=["negative-level", "bad-day"],
)
def test_put_validation_errors(
    client: TestClient, session: Session, day: str, body: dict[str, int], loc: list[str]
) -> None:
    habit = make_habit(session, max_level=2)

    response = client.put(f"/habits/{habit.id}/check-ins/{day}", json=body)

    assert_problem(response, 422)
    assert response.json()["errors"][0]["loc"] == loc
    assert _rows(session, habit) == []


def test_levels_capped_on_read(client: TestClient, session: Session) -> None:
    habit = make_habit(session, max_level=3)
    _ = make_check_in(session, habit, TODAY, 3)
    check_ins = f"/habits/{habit.id}/check-ins?from=2026-12-18&to=2026-12-18"

    assert client.patch(f"/habits/{habit.id}", json={"maxLevel": 1}).status_code == 200

    item = _overview_item(client, habit, "date=2026-12-18")
    assert item["level"] == 1
    assert item["levels"] == [0, 0, 0, 0, 0, 0, 1]
    assert client.get(check_ins).json() == [{"date": "2026-12-18", "level": 1}]
    assert _rows(session, habit) == [(TODAY, 3)]

    assert client.patch(f"/habits/{habit.id}", json={"maxLevel": 3}).status_code == 200

    assert _overview_item(client, habit, "date=2026-12-18")["level"] == 3
    assert client.get(check_ins).json() == [{"date": "2026-12-18", "level": 3}]


def _check_in_history(session: Session, habit: Habit) -> None:
    for day, level in [
        (dt.date(2026, 11, 30), 1),
        (dt.date(2026, 12, 1), 1),
        (dt.date(2026, 12, 5), 0),
        (dt.date(2026, 12, 10), 2),
        (dt.date(2026, 12, 11), 1),
    ]:
        _ = make_check_in(session, habit, day, level)


@pytest.mark.parametrize("archived_at", [None, ARCHIVED], ids=["active", "archived"])
def test_list_check_ins(
    client: TestClient, session: Session, archived_at: dt.datetime | None
) -> None:
    habit = make_habit(session, max_level=2, archived_at=archived_at)
    _check_in_history(session, habit)
    url = f"/habits/{habit.id}/check-ins"

    response = client.get(f"{url}?from=2026-12-01&to=2026-12-10")

    assert response.status_code == 200
    assert response.json() == [
        {"date": "2026-12-01", "level": 1},
        {"date": "2026-12-10", "level": 2},
    ]
    assert client.get(f"{url}?from=2026-12-02&to=2026-12-04").json() == []


def test_list_check_ins_from_after_to(client: TestClient, session: Session) -> None:
    habit = make_habit(session)

    response = client.get(f"/habits/{habit.id}/check-ins?from=2026-12-10&to=2026-12-01")

    assert_problem(response, 422)
    assert response.json()["detail"] == "from (2026-12-10) is after to (2026-12-01)."


def test_list_check_ins_needs_to(client: TestClient, session: Session) -> None:
    habit = make_habit(session)

    response = client.get(f"/habits/{habit.id}/check-ins?from=2026-12-10")

    assert_problem(response, 422)
    assert response.json()["errors"][0]["loc"] == ["query", "to"]


def test_list_check_ins_unknown_habit(client: TestClient) -> None:
    response = client.get("/habits/999/check-ins?from=2026-12-01&to=2026-12-10")

    assert_problem(response, 404)
    assert response.json()["detail"] == "Habit 999 not found."

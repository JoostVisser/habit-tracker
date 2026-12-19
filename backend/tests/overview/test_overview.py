import datetime as dt
import hashlib

import pytest
from fastapi.testclient import TestClient
from sqlalchemy.orm import Session

from habit_tracker_api.clock import server_today
from habit_tracker_api.main import app
from habit_tracker_api.models import Color, Habit
from tests.assertions import assert_problem
from tests.factories import make_check_in, make_habit
from tests.streak_cases import CASE_IDS, STREAK_CASES, StreakCase, case_check_ins

SERVER_TODAY = dt.date(2026, 12, 18)
ARCHIVED = dt.datetime(2026, 1, 1, tzinfo=dt.UTC)
OVERVIEW = "/overview?today=2026-12-18"
ITEM_KEYS = {"id", "name", "maxLevel", "color", "level", "levels", "currentStreak"}


@pytest.fixture(autouse=True)
def fixed_server_date(client: TestClient) -> None:
    """The server's UTC date is 2026-12-18."""
    _ = client  # its teardown clears the override
    app.dependency_overrides[server_today] = lambda: SERVER_TODAY


def _days(first: dt.date, count: int) -> list[dt.date]:
    return [first + dt.timedelta(days=i) for i in range(count)]


def test_overview_shape(client: TestClient, session: Session) -> None:
    a = make_habit(session, name="A", display_order=1, max_level=1, color=Color.RED)
    b = make_habit(session, name="B", display_order=0, max_level=2, color=Color.BLUE)
    _ = make_habit(session, name="C", display_order=0, archived_at=ARCHIVED)

    response = client.get(OVERVIEW)

    assert response.status_code == 200
    body = response.json()
    assert set(body) == {"today", "days", "habits"}
    assert (body["today"], body["days"]) == ("2026-12-18", 7)
    assert [item["id"] for item in body["habits"]] == [b.id, a.id]
    for item in body["habits"]:
        assert set(item) == ITEM_KEYS
        assert (item["levels"], item["currentStreak"]) == ([0] * 7, 0)
    assert body["habits"][0] == {
        "id": b.id,
        "name": "B",
        "maxLevel": 2,
        "color": "blue",
        "level": 0,
        "levels": [0] * 7,
        "currentStreak": 0,
    }


def test_overview_empty(client: TestClient) -> None:
    response = client.get(OVERVIEW)

    assert response.status_code == 200
    assert response.json() == {"today": "2026-12-18", "days": 7, "habits": []}


@pytest.fixture
def window_habit(session: Session) -> Habit:
    habit = make_habit(session, max_level=2)
    for day, level in [(11, 1), (12, 1), (15, 2), (18, 1), (19, 2)]:
        _ = make_check_in(session, habit, dt.date(2026, 12, day), level)
    return habit


@pytest.mark.usefixtures("window_habit")
def test_overview_window(client: TestClient) -> None:
    body = client.get(f"{OVERVIEW}&days=7").json()

    [item] = body["habits"]
    assert item["levels"] == [1, 0, 0, 2, 0, 0, 1]
    assert (item["level"], item["currentStreak"]) == (1, 1)


@pytest.mark.usefixtures("window_habit")
@pytest.mark.parametrize(("days", "length"), [(1, 1), (366, 366)])
def test_overview_days(client: TestClient, days: int, length: int) -> None:
    body = client.get(f"{OVERVIEW}&days={days}").json()

    assert body["days"] == days
    assert len(body["habits"][0]["levels"]) == length
    assert body["habits"][0]["levels"][-1] == 1


@pytest.mark.parametrize(
    ("query", "loc"),
    [
        ("today=2026-12-18&days=0", ["query", "days"]),
        ("today=2026-12-18&days=367", ["query", "days"]),
        ("days=7", ["query", "today"]),
    ],
)
def test_overview_validation(client: TestClient, query: str, loc: list[str]) -> None:
    response = client.get(f"/overview?{query}")

    assert_problem(response, 422)
    assert response.json()["errors"][0]["loc"] == loc


@pytest.mark.parametrize(
    ("query", "detail"),
    [
        ("today=0001-01-01", "today (0001-01-01) is too early for 7 days."),
        ("today=0001-01-03&days=3", "today (0001-01-03) is too early for 3 days."),
    ],
)
def test_overview_today_too_early(
    client: TestClient, session: Session, query: str, detail: str
) -> None:
    _ = make_habit(session)

    response = client.get(f"/overview?{query}")

    assert_problem(response, 422)
    assert response.json()["detail"] == detail


def test_overview_today_bound(client: TestClient) -> None:
    """today may be one day after the server's UTC date (2026-12-18), not two."""
    assert client.get("/overview?today=2026-12-19").status_code == 200

    response = client.get("/overview?today=2026-12-20")

    assert_problem(response, 422)
    assert response.json()["detail"] == (
        "2026-12-20 is in the future (the latest day allowed is 2026-12-19)."
    )


def test_overview_old_date_name_is_rejected(client: TestClient) -> None:
    response = client.get("/overview?date=2026-12-18")

    assert_problem(response, 422)
    assert response.json()["errors"][0]["loc"] == ["query", "today"]


def test_streak_runs_past_the_window(client: TestClient, session: Session) -> None:
    habit = make_habit(session)
    for day in _days(dt.date(2026, 12, 9), 10):
        _ = make_check_in(session, habit, day)

    [item] = client.get(f"{OVERVIEW}&days=3").json()["habits"]

    assert (item["levels"], item["currentStreak"]) == ([1, 1, 1], 10)


@pytest.mark.parametrize("case", STREAK_CASES, ids=CASE_IDS)
def test_streak_case_via_overview(
    client: TestClient, session: Session, case: StreakCase
) -> None:
    habit = make_habit(session, max_level=case["maxLevel"])
    for day, level in case_check_ins(case):
        _ = make_check_in(session, habit, day, level)
    # The server's date follows the case, so a case past 2026-12-18 isn't refused.
    app.dependency_overrides[server_today] = lambda: dt.date.fromisoformat(
        case["today"]
    )

    [item] = client.get(f"/overview?today={case['today']}").json()["habits"]

    assert item["currentStreak"] == case["streak"]


def _etag(content: bytes) -> str:
    return f'"{hashlib.sha256(content).hexdigest()}"'


def test_etag_is_the_body_hash(client: TestClient, session: Session) -> None:
    _ = make_habit(session)

    response = client.get(OVERVIEW)

    assert response.status_code == 200
    assert response.headers["etag"] == _etag(response.content)


@pytest.mark.parametrize(
    "if_none_match",
    ["{etag}", "W/{etag}", '"other", {etag}', '"other",W/{etag}', "*"],
)
def test_matching_etag_gives_304(
    client: TestClient, session: Session, if_none_match: str
) -> None:
    _ = make_habit(session)
    etag = client.get(OVERVIEW).headers["etag"]

    response = client.get(
        OVERVIEW, headers={"If-None-Match": if_none_match.format(etag=etag)}
    )

    assert response.status_code == 304
    assert response.content == b""
    assert response.headers["etag"] == etag


def test_other_etag_gives_the_body(client: TestClient, session: Session) -> None:
    _ = make_habit(session)

    response = client.get(OVERVIEW, headers={"If-None-Match": '"other"'})

    assert response.status_code == 200
    assert response.json()["habits"]
    assert response.headers["etag"] == _etag(response.content)


def test_etag_follows_the_data(client: TestClient, session: Session) -> None:
    habit = make_habit(session)
    put = f"/habits/{habit.id}/check-ins/2026-12-18"
    etag = client.get(OVERVIEW).headers["etag"]

    assert client.put(put, json={"level": 1}).status_code == 200
    changed = client.get(OVERVIEW, headers={"If-None-Match": etag})

    assert changed.status_code == 200
    assert changed.headers["etag"] != etag
    etag = changed.headers["etag"]

    assert client.put(put, json={"level": 1}).status_code == 200
    same = client.get(OVERVIEW, headers={"If-None-Match": etag})

    assert same.status_code == 304

    assert client.patch(f"/habits/{habit.id}", json={"name": "X"}).status_code == 200
    renamed = client.get(OVERVIEW, headers={"If-None-Match": etag})

    assert renamed.status_code == 200
    assert renamed.headers["etag"] != etag


def test_etag_differs_per_days(client: TestClient, session: Session) -> None:
    _ = make_habit(session)

    seven = client.get(f"{OVERVIEW}&days=7").headers["etag"]
    six = client.get(f"{OVERVIEW}&days=6").headers["etag"]

    assert seven != six

import datetime as dt
import hashlib

import pytest
from fastapi.testclient import TestClient
from sqlalchemy.orm import Session

from habit_tracker_api.clock import server_today
from habit_tracker_api.main import app
from habit_tracker_api.models import Habit
from tests.assertions import assert_problem
from tests.factories import make_check_in, make_habit
from tests.streak_cases import CASE_IDS, STREAK_CASES, StreakCase, case_check_ins

SERVER_TODAY = dt.date(2026, 12, 18)
ARCHIVED = dt.datetime(2026, 1, 1, tzinfo=dt.UTC)
Q = "today=2026-12-18&from=2026-12-12&to=2026-12-18"


@pytest.fixture(autouse=True)
def fixed_server_date(client: TestClient) -> None:
    """The server's UTC date is 2026-12-18."""
    _ = client  # its teardown clears the override
    app.dependency_overrides[server_today] = lambda: SERVER_TODAY


def _url(habit_id: int | str, query: str = Q) -> str:
    return f"/habits/{habit_id}/detail?{query}"


@pytest.fixture
def habit(session: Session) -> Habit:
    """Fixture H: a run of 5 before the usual range, a capped level, a level 0 and a
    check-in after the usual today."""
    habit = make_habit(session, max_level=2)
    check_ins = [(day, 1) for day in range(1, 6)]
    check_ins += [(10, 3), (12, 1), (13, 1), (15, 0), (17, 1), (18, 1), (20, 1)]
    for day, level in check_ins:
        _ = make_check_in(session, habit, dt.date(2026, 12, day), level)
    return habit


def test_detail_shape(client: TestClient, habit: Habit) -> None:
    response = client.get(_url(habit.id))

    assert response.status_code == 200
    assert response.json() == {
        "today": "2026-12-18",
        "from": "2026-12-12",
        "to": "2026-12-18",
        "habit": {
            "id": habit.id,
            "name": "Habit",
            "maxLevel": 2,
            "color": "red",
            "archivedAt": None,
        },
        "stats": {"currentStreak": 2, "longestStreak": 5},
        "levels": [1, 1, 0, 0, 0, 1, 1],
    }


@pytest.mark.parametrize(
    ("query", "levels"),
    [
        ("today=2026-12-18&from=2026-12-12&to=2026-12-20", [1, 1, 0, 0, 0, 1, 1, 0, 1]),
        ("today=2026-12-18&from=2026-12-10&to=2026-12-10", [2]),
    ],
)
def test_detail_levels(
    client: TestClient, habit: Habit, query: str, levels: list[int]
) -> None:
    body = client.get(_url(habit.id, query)).json()

    assert body["levels"] == levels
    assert body["stats"] == {"currentStreak": 2, "longestStreak": 5}


@pytest.mark.parametrize("case", STREAK_CASES, ids=CASE_IDS)
def test_streak_case_via_detail(
    client: TestClient, session: Session, case: StreakCase
) -> None:
    habit = make_habit(session, max_level=case["maxLevel"])
    for day, level in case_check_ins(case):
        _ = make_check_in(session, habit, day, level)
    day = case["today"]
    # The server's date follows the case, so a case past 2026-12-18 isn't refused.
    app.dependency_overrides[server_today] = lambda: dt.date.fromisoformat(day)

    body = client.get(_url(habit.id, f"today={day}&from={day}&to={day}")).json()

    assert body["stats"] == {
        "currentStreak": case["streak"],
        "longestStreak": case["longestStreak"],
    }


@pytest.mark.parametrize(
    ("query", "stats"),
    [
        (
            "today=2026-12-18&from=2026-12-03&to=2026-12-04",
            {"currentStreak": 2, "longestStreak": 5},
        ),
        (
            "today=2026-12-04&from=2026-12-03&to=2026-12-04",
            {"currentStreak": 4, "longestStreak": 4},
        ),
    ],
)
def test_longest_streak_ignores_the_range(
    client: TestClient, habit: Habit, query: str, stats: dict[str, int]
) -> None:
    body = client.get(_url(habit.id, query)).json()

    assert body["stats"] == stats
    assert body["levels"] == [1, 1]


def test_detail_without_check_ins(client: TestClient, session: Session) -> None:
    habit = make_habit(session)

    body = client.get(_url(habit.id)).json()

    assert body["levels"] == [0] * 7
    assert body["stats"] == {"currentStreak": 0, "longestStreak": 0}


def test_detail_archived_habit(client: TestClient, session: Session) -> None:
    habit = make_habit(session, archived_at=ARCHIVED)

    response = client.get(_url(habit.id))

    assert response.status_code == 200
    assert response.json()["habit"]["archivedAt"] == "2026-01-01T00:00:00Z"


@pytest.mark.parametrize(
    "query",
    [
        Q,
        "today=2026-12-18&from=2026-12-19&to=2026-12-18",
        "today=2026-12-18&from=2025-01-01&to=2026-01-02",
    ],
)
def test_detail_unknown_habit(client: TestClient, query: str) -> None:
    response = client.get(_url(999, query))

    assert_problem(response, 404)
    assert response.json()["detail"] == "Habit 999 not found."


def test_detail_unknown_habit_with_star_etag(client: TestClient) -> None:
    """`*` matches only an existing resource: an unknown habit is a 404, not a 304."""
    response = client.get(_url(999), headers={"If-None-Match": "*"})

    assert_problem(response, 404)


@pytest.mark.parametrize(
    ("query", "detail"),
    [
        (
            "today=2026-12-18&from=2026-12-19&to=2026-12-18",
            "from (2026-12-19) is after to (2026-12-18).",
        ),
        (
            "today=2026-12-18&from=2025-01-01&to=2026-01-02",
            "The range from 2025-01-01 to 2026-01-02 is 367 days; at most 366.",
        ),
    ],
)
def test_detail_range_errors(
    client: TestClient, habit: Habit, query: str, detail: str
) -> None:
    response = client.get(_url(habit.id, query))

    assert_problem(response, 422)
    assert response.json()["detail"] == detail


def test_detail_today_bound(client: TestClient, habit: Habit) -> None:
    """today may be one day after the server's UTC date (2026-12-18), not two; `to` may
    run past it."""
    ok = client.get(_url(habit.id, "today=2026-12-19&from=2026-12-12&to=2027-01-31"))
    assert ok.status_code == 200

    response = client.get(
        _url(habit.id, "today=2026-12-20&from=2026-12-12&to=2026-12-18")
    )

    assert_problem(response, 422)
    assert response.json()["detail"] == (
        "2026-12-20 is in the future (the latest day allowed is 2026-12-19)."
    )


def test_detail_old_date_name_is_rejected(client: TestClient, habit: Habit) -> None:
    response = client.get(
        _url(habit.id, "date=2026-12-18&from=2026-12-12&to=2026-12-18")
    )

    assert_problem(response, 422)
    assert response.json()["errors"][0]["loc"] == ["query", "today"]


@pytest.mark.parametrize(
    ("habit_id", "query", "status", "detail"),
    [
        # 404 before the today bound: with the habit, this query would be a 422.
        (999, "today=2026-12-20&from=2026-12-19&to=2026-12-18", 404, "Habit 999"),
        # The today bound before from-after-to and the range cap.
        (None, "today=2026-12-20&from=2026-12-19&to=2026-12-18", 422, "in the future"),
        (None, "today=2026-12-20&from=2025-01-01&to=2026-01-02", 422, "in the future"),
    ],
)
def test_detail_error_order(
    client: TestClient,
    habit: Habit,
    habit_id: int | None,
    query: str,
    status: int,
    detail: str,
) -> None:
    response = client.get(_url(habit_id or habit.id, query))

    assert_problem(response, status)
    assert detail in response.json()["detail"]


@pytest.mark.parametrize(
    ("query", "length"),
    [
        ("today=2026-12-18&from=2024-01-01&to=2024-12-31", 366),
        ("today=0001-01-01&from=0001-01-01&to=0001-01-01", 1),
    ],
)
def test_detail_range(
    client: TestClient, habit: Habit, query: str, length: int
) -> None:
    response = client.get(_url(habit.id, query))

    assert response.status_code == 200
    assert len(response.json()["levels"]) == length


@pytest.mark.parametrize(
    ("path", "query", "loc"),
    [
        ("1", "from=2026-12-12&to=2026-12-18", ["query", "today"]),
        ("1", "today=2026-12-18&to=2026-12-18", ["query", "from"]),
        ("1", "today=2026-12-18&from=2026-12-12", ["query", "to"]),
        ("1", "today=2026-12-18&from=x&to=2026-12-18", ["query", "from"]),
        ("abc", Q, ["path", "habit_id"]),
    ],
)
def test_detail_validation(
    client: TestClient, path: str, query: str, loc: list[str]
) -> None:
    response = client.get(_url(path, query))

    assert_problem(response, 422)
    assert response.json()["errors"][0]["loc"] == loc


def _etag(content: bytes) -> str:
    return f'"{hashlib.sha256(content).hexdigest()}"'


def test_detail_etag(client: TestClient, habit: Habit) -> None:
    response = client.get(_url(habit.id))

    assert response.status_code == 200
    assert response.headers["etag"] == _etag(response.content)

    other = client.get(_url(habit.id), headers={"If-None-Match": '"other"'})

    assert other.status_code == 200
    assert other.headers["etag"] == response.headers["etag"]


@pytest.mark.parametrize(
    "if_none_match", ["{etag}", "W/{etag}", '"other", {etag}', "*"]
)
def test_detail_304(client: TestClient, habit: Habit, if_none_match: str) -> None:
    etag = client.get(_url(habit.id)).headers["etag"]

    response = client.get(
        _url(habit.id), headers={"If-None-Match": if_none_match.format(etag=etag)}
    )

    assert response.status_code == 304
    assert response.content == b""
    assert response.headers["etag"] == etag


def test_detail_etag_follows_the_data(client: TestClient, habit: Habit) -> None:
    put = f"/habits/{habit.id}/check-ins/2026-12-14"
    etag = client.get(_url(habit.id)).headers["etag"]

    assert client.put(put, json={"level": 1}).status_code == 200
    changed = client.get(_url(habit.id), headers={"If-None-Match": etag})

    assert changed.status_code == 200
    assert changed.headers["etag"] != etag
    etag = changed.headers["etag"]

    assert client.put(put, json={"level": 1}).status_code == 200
    same = client.get(_url(habit.id), headers={"If-None-Match": etag})

    assert same.status_code == 304

    assert client.patch(f"/habits/{habit.id}", json={"name": "X"}).status_code == 200
    renamed = client.get(_url(habit.id), headers={"If-None-Match": etag})

    assert renamed.status_code == 200
    assert renamed.headers["etag"] != etag
    etag = renamed.headers["etag"]

    other_range = client.get(
        _url(habit.id, "today=2026-12-18&from=2026-12-12&to=2026-12-19"),
        headers={"If-None-Match": etag},
    )

    assert other_range.status_code == 200
    assert other_range.headers["etag"] != etag

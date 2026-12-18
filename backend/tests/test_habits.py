from datetime import UTC, datetime
from unittest.mock import ANY

import pytest
from fastapi.testclient import TestClient
from sqlalchemy.orm import Session

from habit_tracker_api.models import Color, Habit
from tests.assertions import assert_problem
from tests.factories import make_habit


def test_create_habit(client: TestClient) -> None:
    response = client.post("/habits", json={"name": "New Habit"})

    assert response.status_code == 201
    body = response.json()

    assert body == {
        "id": ANY,
        "name": "New Habit",
        "maxLevel": 1,
        "color": "red",
        "createdAt": ANY,
        "archivedAt": None,
    }
    assert body["createdAt"].endswith("Z")


def test_create_habit_goes_to_end(client: TestClient, session: Session) -> None:
    _ = make_habit(session, name="A", display_order=4)
    _ = make_habit(session, name="W", display_order=9, archived_at=ARCHIVED)

    response = client.post("/habits", json={"name": "New"})

    assert response.status_code == 201
    new = session.get(Habit, response.json()["id"])
    assert new is not None
    assert new.display_order == 5
    assert client.get("/habits").json()[-1]["id"] == new.id


def test_update_habit(client: TestClient, session: Session) -> None:
    habit = make_habit(session, name="Old", max_level=3, color=Color.BLUE)

    response = client.patch(f"/habits/{habit.id}", json={"name": "Updated Habit"})

    assert response.status_code == 200
    assert response.json() == {
        "id": habit.id,
        "name": "Updated Habit",
        "maxLevel": 3,
        "color": "blue",
        "createdAt": ANY,
        "archivedAt": None,
    }
    session.expire_all()
    assert (habit.name, habit.max_level, habit.color) == (
        "Updated Habit",
        3,
        Color.BLUE,
    )


def test_update_habit_max_level_and_color(client: TestClient, session: Session) -> None:
    habit = make_habit(session, name="Read", max_level=1, color=Color.RED)

    body = client.patch(
        f"/habits/{habit.id}", json={"maxLevel": 3, "color": "green"}
    ).json()

    assert (body["name"], body["maxLevel"], body["color"]) == ("Read", 3, "green")
    session.expire_all()
    assert (habit.max_level, habit.color) == (3, Color.GREEN)


@pytest.mark.parametrize("change", [{"name": ""}, {"maxLevel": 0}, {"color": "beige"}])
def test_update_habit_rejects_invalid_fields(
    client: TestClient, session: Session, change: dict[str, object]
) -> None:
    habit = make_habit(session, name="Read", max_level=2)

    response = client.patch(f"/habits/{habit.id}", json=change)

    assert_problem(response, 422)
    session.expire_all()
    assert (habit.name, habit.max_level, habit.color) == ("Read", 2, Color.RED)


ARCHIVED = datetime(2026, 1, 1, tzinfo=UTC)
HABIT_KEYS = {
    "id",
    "name",
    "maxLevel",
    "color",
    "createdAt",
    "archivedAt",
}


def _orders(session: Session, *habits: Habit) -> list[int]:
    session.expire_all()
    return [h.display_order for h in habits]


def test_list_habits_active_in_display_order(
    client: TestClient, session: Session
) -> None:
    a = make_habit(session, name="A", display_order=1)
    b = make_habit(session, name="B", display_order=0)
    _ = make_habit(session, name="C", display_order=0, archived_at=ARCHIVED)

    response = client.get("/habits")

    assert response.status_code == 200
    body = response.json()
    assert [h["id"] for h in body] == [b.id, a.id]
    assert all(set(h) == HABIT_KEYS for h in body)


def test_list_habits_empty(client: TestClient) -> None:
    response = client.get("/habits")

    assert response.status_code == 200
    assert response.json() == []


def test_list_habits_ties_in_creation_order(
    client: TestClient, session: Session
) -> None:
    first = make_habit(session, name="First")
    second = make_habit(session, name="Second")

    body = client.get("/habits").json()

    assert [h["id"] for h in body] == [first.id, second.id]


def test_list_archived_newest_first(client: TestClient, session: Session) -> None:
    a = make_habit(session, name="A", display_order=0, archived_at=ARCHIVED)
    b = make_habit(
        session,
        name="B",
        display_order=5,
        archived_at=datetime(2026, 3, 1, tzinfo=UTC),
    )
    _ = make_habit(session, name="C")

    response = client.get("/habits?status=archived")

    assert response.status_code == 200
    body = response.json()
    assert [h["id"] for h in body] == [b.id, a.id]
    assert all(set(h) == HABIT_KEYS for h in body)
    assert body[0]["archivedAt"] == "2026-03-01T00:00:00Z"


def test_list_archived_ties_by_higher_id(client: TestClient, session: Session) -> None:
    first = make_habit(session, name="First", archived_at=ARCHIVED)
    second = make_habit(session, name="Second", archived_at=ARCHIVED)

    body = client.get("/habits?status=archived").json()

    assert [h["id"] for h in body] == [second.id, first.id]


def test_list_archived_empty(client: TestClient, session: Session) -> None:
    _ = make_habit(session)

    response = client.get("/habits?status=archived")

    assert response.status_code == 200
    assert response.json() == []


def test_list_status_active_is_default(client: TestClient, session: Session) -> None:
    a = make_habit(session, name="A", display_order=1)
    b = make_habit(session, name="B", display_order=0)
    _ = make_habit(session, name="C", archived_at=ARCHIVED)

    response = client.get("/habits?status=active")

    assert response.status_code == 200
    assert response.json() == client.get("/habits").json()
    assert [h["id"] for h in response.json()] == [b.id, a.id]


def test_list_status_all_active_then_archived(
    client: TestClient, session: Session
) -> None:
    a = make_habit(session, name="A", display_order=1)
    old = make_habit(session, name="Old", display_order=0, archived_at=ARCHIVED)
    b = make_habit(session, name="B", display_order=0)
    new = make_habit(
        session,
        name="New",
        display_order=5,
        archived_at=datetime(2026, 3, 1, tzinfo=UTC),
    )

    response = client.get("/habits?status=all")

    assert response.status_code == 200
    body = response.json()
    assert [h["id"] for h in body] == [b.id, a.id, new.id, old.id]
    assert all(set(h) == HABIT_KEYS for h in body)


def test_list_status_invalid_value(client: TestClient) -> None:
    response = client.get("/habits?status=maybe")

    assert_problem(response, 422)
    body = response.json()
    assert body["detail"] == "Request validation failed."
    assert body["errors"][0]["loc"] == ["query", "status"]


def test_list_archived_round_trip(client: TestClient, session: Session) -> None:
    habit = make_habit(session, name="A", display_order=0)
    other = make_habit(session, name="B", display_order=1)

    _ = client.patch(f"/habits/{habit.id}", json={"archived": True})
    archived = client.get("/habits?status=archived").json()

    assert [h["id"] for h in archived] == [habit.id]
    assert archived[0]["archivedAt"] is not None

    _ = client.patch(f"/habits/{habit.id}", json={"archived": False})

    assert client.get("/habits?status=archived").json() == []
    assert [h["id"] for h in client.get("/habits").json()] == [other.id, habit.id]


def test_get_habit_same_as_list_item(client: TestClient, session: Session) -> None:
    a = make_habit(session, name="A")

    response = client.get(f"/habits/{a.id}")

    assert response.status_code == 200
    assert response.json() == client.get("/habits").json()[0]


def test_get_archived_habit(client: TestClient, session: Session) -> None:
    c = make_habit(session, name="C", archived_at=ARCHIVED)

    response = client.get(f"/habits/{c.id}")

    assert response.status_code == 200
    assert response.json()["archivedAt"].endswith("Z")


def test_get_unknown_habit_is_404_problem(client: TestClient) -> None:
    response = client.get("/habits/999")

    assert_problem(response, 404)
    assert response.json() == {
        "type": "about:blank",
        "title": "Not Found",
        "status": 404,
        "detail": "Habit 999 not found.",
    }


def test_reorder_habits(client: TestClient, session: Session) -> None:
    a = make_habit(session, name="A", display_order=0)
    b = make_habit(session, name="B", display_order=1)
    c = make_habit(session, name="C", display_order=2)

    response = client.put("/habits/order", json=[c.id, a.id, b.id])

    assert response.status_code == 200
    body = response.json()
    assert [h["id"] for h in body] == [c.id, a.id, b.id]
    assert _orders(session, c, a, b) == [0, 1, 2]
    assert client.get("/habits").json() == body


def test_reorder_closes_gaps_and_skips_archived(
    client: TestClient, session: Session
) -> None:
    x = make_habit(session, name="X", display_order=0)
    y = make_habit(session, name="Y", display_order=5)
    z = make_habit(session, name="Z", display_order=7)
    w = make_habit(session, name="W", display_order=3, archived_at=ARCHIVED)

    response = client.put("/habits/order", json=[z.id, x.id, y.id])

    assert response.status_code == 200
    assert [h["id"] for h in response.json()] == [z.id, x.id, y.id]
    assert _orders(session, z, x, y, w) == [0, 1, 2, 3]


@pytest.mark.parametrize("case", ["missing", "duplicate", "unknown", "archived"])
def test_reorder_rejects_wrong_ids(
    client: TestClient, session: Session, case: str
) -> None:
    a = make_habit(session, name="A", display_order=0)
    b = make_habit(session, name="B", display_order=1)
    c = make_habit(session, name="C", display_order=2)
    w = make_habit(session, name="W", display_order=3, archived_at=ARCHIVED)
    ids = {
        "missing": [c.id, b.id],
        "duplicate": [c.id, b.id, a.id, a.id],
        "unknown": [c.id, b.id, a.id, 999],
        "archived": [c.id, b.id, a.id, w.id],
    }[case]
    named = {"missing": a.id, "duplicate": a.id, "unknown": 999, "archived": w.id}[case]

    response = client.put("/habits/order", json=ids)

    assert_problem(response, 422)
    body = response.json()
    assert body["title"] == "Unprocessable Content"
    assert str(named) in body["detail"]
    assert "errors" not in body
    assert _orders(session, a, b, c, w) == [0, 1, 2, 3]


def test_reorder_empty(client: TestClient, session: Session) -> None:
    response = client.put("/habits/order", json=[])
    assert response.status_code == 200
    assert response.json() == []

    _ = make_habit(session, name="A")
    assert_problem(client.put("/habits/order", json=[]), 422)


def test_unarchive_goes_to_end(client: TestClient, session: Session) -> None:
    a = make_habit(session, name="A", display_order=0)
    _ = make_habit(session, name="B", display_order=4)
    c = make_habit(session, name="C", display_order=1, archived_at=ARCHIVED)

    response = client.patch(f"/habits/{c.id}", json={"archived": False})

    assert response.status_code == 200
    body = response.json()
    assert body["archivedAt"] is None
    assert _orders(session, a, c) == [0, 5]
    assert client.get("/habits").json()[-1]["id"] == c.id


def test_unarchive_only_habit_goes_to_zero(
    client: TestClient, session: Session
) -> None:
    c = make_habit(session, name="C", display_order=3, archived_at=ARCHIVED)

    response = client.patch(f"/habits/{c.id}", json={"archived": False})

    assert response.json()["archivedAt"] is None
    assert _orders(session, c) == [0]


def test_patch_without_real_change_moves_nothing(
    client: TestClient, session: Session
) -> None:
    a = make_habit(session, name="A", display_order=0)
    b = make_habit(session, name="B", display_order=1)
    c = make_habit(session, name="C", display_order=1, archived_at=ARCHIVED)

    b_body = client.patch(f"/habits/{b.id}", json={"archived": False}).json()
    c_body = client.patch(f"/habits/{c.id}", json={"name": "X"}).json()

    assert _orders(session, a, b, c) == [0, 1, 1]
    assert b_body["archivedAt"] is None
    assert c_body["archivedAt"] == "2026-01-01T00:00:00Z"


def test_archive_keeps_orders(client: TestClient, session: Session) -> None:
    a = make_habit(session, name="A", display_order=0)
    b = make_habit(session, name="B", display_order=1)
    c = make_habit(session, name="C", display_order=2)

    response = client.patch(f"/habits/{b.id}", json={"archived": True})

    body = response.json()
    assert body["archivedAt"] is not None
    assert _orders(session, a, b, c) == [0, 1, 2]
    assert [h["id"] for h in client.get("/habits").json()] == [a.id, c.id]


def test_rearchive_keeps_archived_at(client: TestClient, session: Session) -> None:
    c = make_habit(session, name="C", archived_at=ARCHIVED)

    response = client.patch(f"/habits/{c.id}", json={"archived": True})

    assert response.json()["archivedAt"] == "2026-01-01T00:00:00Z"

from unittest.mock import ANY

from factories import make_habit
from fastapi.testclient import TestClient
from sqlalchemy.orm import Session


def test_create_habit(client: TestClient) -> None:
    response = client.post("/habits", json={"name": "New Habit"})

    assert response.status_code == 201
    body = response.json()

    assert body == {
        "id": ANY,
        "name": "New Habit",
        "maxLevel": 1,
        "color": "red",
        "displayOrder": 0,
        "createdAt": ANY,
        "archivedAt": None,
    }
    assert body["createdAt"].endswith("Z")


def test_update_habit(client: TestClient, session: Session) -> None:
    habit = make_habit(session, name="Old", max_level=3)
    response = client.patch(f"/habits/{habit.id}", json={"name": "Updated Habit"})

    assert response.status_code == 200
    body = response.json()
    assert body["name"] == "Updated Habit"
    assert body["maxLevel"] == 3

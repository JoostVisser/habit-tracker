from unittest.mock import ANY

from fastapi.testclient import TestClient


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

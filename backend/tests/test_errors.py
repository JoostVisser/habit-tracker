import asyncio
import json

import pytest
from fastapi import HTTPException, Request
from fastapi.testclient import TestClient
from httpx2 import Response

from habit_tracker_api import services
from habit_tracker_api.main import app, http_error


def _assert_problem(response: Response, status: int) -> None:
    assert response.status_code == status
    assert response.headers["content-type"].startswith("application/problem+json")
    body = response.json()
    assert body["type"] == "about:blank"
    assert body["status"] == status
    assert isinstance(body["title"], str)
    assert isinstance(body["detail"], str)


def test_request_validation_is_problem_with_errors(client: TestClient) -> None:
    response = client.put("/habits/order", json=["a"])

    _assert_problem(response, 422)
    body = response.json()
    assert body["detail"] == "Request validation failed."
    assert body["errors"][0]["loc"] == ["body", 0]
    assert "input" not in body["errors"][0]


def test_patch_unknown_habit_is_404_problem(client: TestClient) -> None:
    response = client.patch("/habits/999", json={"name": "x"})

    _assert_problem(response, 404)
    body = response.json()
    assert body["detail"] == "Habit 999 not found."


def test_unknown_route_is_404_problem(client: TestClient) -> None:
    response = client.get("/nope")

    _assert_problem(response, 404)


def test_wrong_method_is_405_problem(client: TestClient) -> None:
    response = client.delete("/habits")

    _assert_problem(response, 405)


def test_openapi_documents_problem(client: TestClient) -> None:
    schema = client.get("/openapi.json").json()

    assert "Problem" in schema["components"]["schemas"]
    not_found = schema["paths"]["/habits/{habit_id}"]["get"]["responses"]["404"]
    ref = not_found["content"]["application/problem+json"]["schema"]["$ref"]
    assert ref == "#/components/schemas/Problem"


@pytest.mark.usefixtures("client")  # the test DB
def test_unhandled_error_is_500_problem(monkeypatch: pytest.MonkeyPatch) -> None:
    def fail(*_args: object) -> None:
        raise RuntimeError("secret internals")

    monkeypatch.setattr(services, "list_habits", fail)
    with TestClient(app, raise_server_exceptions=False) as server:
        response = server.get("/habits")

    _assert_problem(response, 500)
    assert "secret" not in response.text


@pytest.mark.parametrize(
    ("detail", "expected"),
    [
        ("Gone", "Gone"),
        ({"code": "x"}, "The request could not be completed."),
        (["x"], "The request could not be completed."),
    ],
)
def test_http_detail_string_kept_structured_generic(
    detail: object, expected: str
) -> None:
    """A dict or list detail would show as a Python repr; a string detail is kept as is."""
    exc = HTTPException(status_code=409, detail=detail)

    response = asyncio.run(http_error(Request({"type": "http"}), exc))

    body = json.loads(bytes(response.body))
    assert body["status"] == 409
    assert body["detail"] == expected

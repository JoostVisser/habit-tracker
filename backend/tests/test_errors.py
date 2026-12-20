import asyncio
import json

import pytest
from fastapi import HTTPException, Request
from fastapi.testclient import TestClient

from habit_tracker_api.habits import service
from habit_tracker_api.main import app, http_error
from tests.assertions import assert_problem


def test_request_validation_is_problem_with_errors(client: TestClient) -> None:
    response = client.put("/habits/order", json=["a"])

    assert_problem(response, 422)
    body = response.json()
    assert body["detail"] == "Request validation failed."
    assert body["errors"][0]["loc"] == ["body", 0]
    assert "input" not in body["errors"][0]


def test_patch_unknown_habit_is_404_problem(client: TestClient) -> None:
    response = client.patch("/habits/999", json={"name": "x"})

    assert_problem(response, 404)
    body = response.json()
    assert body["detail"] == "Habit 999 not found."


def test_unknown_route_is_404_problem(client: TestClient) -> None:
    response = client.get("/nope")

    assert_problem(response, 404)


def test_wrong_method_is_405_problem(client: TestClient) -> None:
    response = client.delete("/habits")

    assert_problem(response, 405)


def test_openapi_documents_problem(client: TestClient) -> None:
    schema = client.get("/openapi.json").json()

    assert "Problem" in schema["components"]["schemas"]
    not_found = schema["paths"]["/habits/{habit_id}"]["get"]["responses"]["404"]
    ref = not_found["content"]["application/problem+json"]["schema"]["$ref"]
    assert ref == "#/components/schemas/Problem"


def test_unhandled_error_is_500_problem(
    client: TestClient, monkeypatch: pytest.MonkeyPatch
) -> None:
    def fail(*_args: object) -> None:
        raise RuntimeError("secret internals")

    monkeypatch.setattr(service, "list_habits", fail)
    with TestClient(
        app, raise_server_exceptions=False, headers=dict(client.headers)
    ) as server:
        response = server.get("/habits")

    assert_problem(response, 500)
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

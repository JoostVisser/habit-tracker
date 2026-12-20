"""`GET /health`: liveness, open to everyone, no database."""

from collections.abc import Iterator
from typing import Never

import pytest
from fastapi.testclient import TestClient
from httpx2 import Response

from habit_tracker_api.db import get_engine
from habit_tracker_api.main import app
from tests.assertions import assert_problem


def test_health_is_ok_without_a_token(unauthorized_client: TestClient) -> None:
    assert_ok(unauthorized_client.get("/health"))


def test_health_is_ok_with_a_bad_token(unauthorized_client: TestClient) -> None:
    headers = {"Authorization": "Bearer ht_not-a-real-token"}

    assert_ok(unauthorized_client.get("/health", headers=headers))


def test_health_is_ok_with_a_valid_token(client: TestClient) -> None:
    assert_ok(client.get("/health"))


@pytest.mark.usefixtures("no_database")
def test_health_needs_no_database_dependency(unauthorized_client: TestClient) -> None:
    assert_ok(unauthorized_client.get("/health"))


def test_post_is_405_problem(unauthorized_client: TestClient) -> None:
    response = unauthorized_client.post("/health")

    assert_problem(response, 405)
    assert response.headers["allow"] == "GET"


def test_head_is_405(unauthorized_client: TestClient) -> None:
    response = unauthorized_client.head("/health")

    assert response.status_code == 405
    assert response.headers["allow"] == "GET"


def test_health_is_not_in_the_openapi_schema() -> None:
    assert "/health" not in app.openapi()["paths"]


def assert_ok(response: Response) -> None:
    assert response.status_code == 200
    assert response.headers["content-type"].startswith("application/json")
    assert response.json() == {"status": "ok"}


@pytest.fixture
def no_database(unauthorized_client: TestClient) -> Iterator[None]:
    """Asking for the engine fails, so a database dependency added to the route shows.

    `unauthorized_client` is set up first, so this override wins.
    """
    _ = unauthorized_client  # its teardown clears the override
    app.dependency_overrides[get_engine] = raise_no_database
    yield


def raise_no_database() -> Never:
    raise RuntimeError("no database")

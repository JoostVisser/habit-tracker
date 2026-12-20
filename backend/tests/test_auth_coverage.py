"""Every API route needs a device token, except a short open list."""

from typing import cast

from fastapi.testclient import TestClient
from starlette.routing import Route

from habit_tracker_api.main import app
from tests.assertions import assert_problem

OPEN = {"/docs", "/openapi.json"}


def _operations() -> list[tuple[str, str]]:
    # FastAPI 0.168 keeps included routers as one `_IncludedRouter` in `app.routes`,
    # so the protected operations are read from the schema.
    paths = cast(dict[str, dict[str, object]], app.openapi()["paths"])
    return [(method, path) for path, ops in paths.items() for method in ops]


def test_top_level_routes_are_only_the_open_ones() -> None:
    """A route added to `app` itself, not the protected router, fails here."""
    top_level = {route.path for route in app.routes if isinstance(route, Route)}

    assert top_level == OPEN


def test_every_operation_needs_a_token(unauthorized_client: TestClient) -> None:
    operations = _operations()
    assert len(operations) >= 9

    for method, path in operations:
        url = path.replace("{habit_id}", "1").replace("{day}", "2026-01-01")
        response = unauthorized_client.request(method, url)

        assert_problem(response, 401)
        assert response.headers["www-authenticate"] == "Bearer", (method, path)


def test_open_routes_need_no_token(unauthorized_client: TestClient) -> None:
    for path in OPEN:
        assert unauthorized_client.get(path).status_code == 200, path

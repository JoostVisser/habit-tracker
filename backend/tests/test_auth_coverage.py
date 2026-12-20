"""Every API route needs a device token, except a short open list."""

from collections.abc import Iterable
from typing import cast

from fastapi.routing import APIRoute
from fastapi.testclient import TestClient
from starlette.routing import BaseRoute, Route

from habit_tracker_api.main import app
from tests.assertions import assert_problem

OPEN = {"/docs", "/openapi.json", "/health"}


def test_top_level_routes_are_only_the_open_ones() -> None:
    """A route added to `app` itself, not the protected router, fails here."""
    top_level = {route.path for route in app.routes if isinstance(route, Route)}

    assert top_level == OPEN


def test_the_walk_finds_every_documented_operation() -> None:
    paths = cast(dict[str, dict[str, object]], app.openapi()["paths"])
    documented = {(m.upper(), path) for path, ops in paths.items() for m in ops}

    assert documented <= set(_operations())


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


def _api_routes(routes: Iterable[BaseRoute]) -> list[APIRoute]:
    """Every APIRoute, hidden ones (`include_in_schema=False`) too.

    FastAPI 0.168 keeps an included router as one `_IncludedRouter` in `app.routes`,
    holding the router as `original_router`, so this walks into those.
    """
    found: list[APIRoute] = []
    for route in routes:
        if isinstance(route, APIRoute):
            found.append(route)
        inner = cast(object, getattr(route, "original_router", None))
        if inner is not None:
            found += _api_routes(cast(list[BaseRoute], getattr(inner, "routes", [])))
    return found


def _operations() -> list[tuple[str, str]]:
    return sorted(
        {
            (method, route.path)
            for route in _api_routes(app.routes)
            if route.path not in OPEN
            for method in set[str](route.methods or ()) - {"HEAD"}
        }
    )

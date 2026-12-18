"""Shared assertions."""

from httpx2 import Response


def assert_problem(response: Response, status: int) -> None:
    """A problem+json response (RFC 9457) with this status."""
    assert response.status_code == status
    assert response.headers["content-type"].startswith("application/problem+json")
    body = response.json()
    assert body["type"] == "about:blank"
    assert body["status"] == status
    assert isinstance(body["title"], str)
    assert isinstance(body["detail"], str)

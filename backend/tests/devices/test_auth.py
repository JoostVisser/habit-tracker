import pytest
from fastapi.testclient import TestClient
from sqlalchemy.orm import Session

from habit_tracker_api.device import service
from tests.assertions import assert_problem

DETAIL = "Invalid or missing device token."


def assert_unauthorized(client: TestClient, headers: dict[str, str]) -> None:
    response = client.get("/habits", headers=headers)

    assert_problem(response, 401)
    assert response.headers["www-authenticate"] == "Bearer"
    assert response.json()["detail"] == DETAIL


def test_no_header_is_401(unauthorized_client: TestClient) -> None:
    assert_unauthorized(unauthorized_client, {})


@pytest.mark.parametrize("value", ["Basic dXNlcjpwYXNz", "Token abc", "Bearer"])
def test_other_scheme_or_no_credentials_is_401(
    unauthorized_client: TestClient, value: str
) -> None:
    assert_unauthorized(unauthorized_client, {"Authorization": value})


def test_unknown_token_is_401(unauthorized_client: TestClient) -> None:
    token, _ = service._generate_token()  # pyright: ignore[reportPrivateUsage]

    assert_unauthorized(unauthorized_client, {"Authorization": f"Bearer {token}"})


def test_revoked_token_is_401(
    unauthorized_client: TestClient, session: Session
) -> None:
    device, token = service.create_device(session, "panel")
    _ = service.revoke_device(session, device.id)

    assert_unauthorized(unauthorized_client, {"Authorization": f"Bearer {token}"})


def test_valid_token_is_accepted(
    unauthorized_client: TestClient, session: Session
) -> None:
    _, token = service.create_device(session, "panel")

    response = unauthorized_client.get(
        "/habits", headers={"Authorization": f"Bearer {token}"}
    )

    assert response.status_code == 200

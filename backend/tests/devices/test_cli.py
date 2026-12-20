import re

import pytest
from fastapi.testclient import TestClient
from sqlalchemy import Engine
from typer.testing import CliRunner

from habit_tracker_api import cli
from tests.assertions import assert_problem

runner = CliRunner()


@pytest.fixture(autouse=True)
def test_engine(engine: Engine, monkeypatch: pytest.MonkeyPatch) -> None:
    """The CLI opens its own session: point it at the test database."""
    monkeypatch.setattr(cli, "get_engine", lambda: engine)


def create(name: str) -> str:
    result = runner.invoke(cli.app, ["device", "create", name])
    assert result.exit_code == 0, result.output
    match = re.search(r"^Token: (ht_\S+)$", result.output, re.MULTILINE)
    assert match, result.output
    token = match.group(1)
    assert result.output.count(token) == 1
    return token


def test_create_prints_a_working_token_once(unauthorized_client: TestClient) -> None:
    token = create("panel")

    response = unauthorized_client.get(
        "/habits", headers={"Authorization": f"Bearer {token}"}
    )
    assert response.status_code == 200


def test_revoke_makes_the_token_401(unauthorized_client: TestClient) -> None:
    token = create("panel")

    result = runner.invoke(cli.app, ["device", "revoke", "panel"])

    assert result.exit_code == 0, result.output
    assert "Device 'panel' has been revoked" in result.output
    response = unauthorized_client.get(
        "/habits", headers={"Authorization": f"Bearer {token}"}
    )
    assert_problem(response, 401)


def test_create_shows_the_stripped_name() -> None:
    result = runner.invoke(cli.app, ["device", "create", " panel "])

    assert result.exit_code == 0, result.output
    assert "Device 1 (panel)" in result.output
    assert " panel " not in result.output


def test_revoke_strips_the_name() -> None:
    _ = create("panel")

    result = runner.invoke(cli.app, ["device", "revoke", " panel "])

    assert result.exit_code == 0, result.output


def test_revoke_unknown_name_is_a_clear_error() -> None:
    result = runner.invoke(cli.app, ["device", "revoke", "nope"])

    assert result.exit_code == 1
    assert "No active device named 'nope'." in result.output


def test_create_duplicate_name_is_a_clear_error() -> None:
    _ = create("panel")

    result = runner.invoke(cli.app, ["device", "create", "panel"])

    assert result.exit_code == 1
    assert "An active device named 'panel' already exists." in result.output
    assert "Token" not in result.output


def test_list_shows_every_device() -> None:
    _ = create("panel")
    _ = create("watch")
    _ = runner.invoke(cli.app, ["device", "revoke", "watch"])

    result = runner.invoke(cli.app, ["device", "list"])

    assert result.exit_code == 0, result.output
    rows = {
        cells[1]: cells[2]
        for line in result.output.splitlines()
        if len(cells := line.replace("│", " ").split()) == 3 and cells[0].isdecimal()
    }
    assert rows == {"panel": "False", "watch": "True"}
    assert "ht_" not in result.output


def test_list_without_devices() -> None:
    result = runner.invoke(cli.app, ["device", "list"])

    assert result.exit_code == 0
    assert "No devices" in result.output

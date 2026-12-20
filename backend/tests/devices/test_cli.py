import re
from datetime import UTC, datetime

import pytest
from fastapi.testclient import TestClient
from sqlalchemy import Engine, update
from sqlalchemy.orm import Session
from typer.testing import CliRunner

from habit_tracker_api import cli
from habit_tracker_api.models import Device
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


def test_list_shows_every_device(engine: Engine) -> None:
    _ = create("panel")
    _ = create("watch")
    _ = runner.invoke(cli.app, ["device", "revoke", "watch"])
    with Session(engine) as session:
        created_at = datetime(2026, 1, 2, 3, 4, 56, tzinfo=UTC)
        _ = session.execute(update(Device).values(created_at=created_at))
        session.commit()

    result = runner.invoke(cli.app, ["device", "list"])

    assert result.exit_code == 0, result.output
    rows = {
        cells[1]: cells[2:]
        for line in result.output.splitlines()
        if len(cells := [c.strip() for c in line.strip("│").split("│")]) == 4
    }
    assert rows == {
        "panel": ["2026-01-02 03:04", "False"],
        "watch": ["2026-01-02 03:04", "True"],
    }
    assert "ht_" not in result.output


def test_list_without_devices() -> None:
    result = runner.invoke(cli.app, ["device", "list"])

    assert result.exit_code == 0
    assert "No devices" in result.output


@pytest.mark.parametrize("name", ["x[/]", "[red]x", "a[b]", ":smile:"])
def test_names_are_shown_literally_not_as_rich_markup(name: str) -> None:
    created = runner.invoke(cli.app, ["device", "create", name])
    assert created.exit_code == 0, created.output
    assert f"Device 1 ({name})" in created.output

    listed = runner.invoke(cli.app, ["device", "list"])
    assert listed.exit_code == 0, listed.output
    assert name in listed.output

    duplicate = runner.invoke(cli.app, ["device", "create", name])
    assert duplicate.exit_code == 1, duplicate.output
    assert f"An active device named '{name}' already exists." in duplicate.output

    revoked = runner.invoke(cli.app, ["device", "revoke", name])
    assert revoked.exit_code == 0, revoked.output
    assert f"Device '{name}' has been revoked." in revoked.output

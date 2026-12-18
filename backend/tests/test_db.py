"""The test database is the migrated schema, per test, and the engine is lazy."""

import os
import subprocess
import sys
from collections.abc import Iterator
from datetime import date
from pathlib import Path

import pytest
from alembic.script import ScriptDirectory
from fastapi.testclient import TestClient
from sqlalchemy import Engine, func, select, text
from sqlalchemy.exc import IntegrityError
from sqlalchemy.orm import Session

from habit_tracker_api.config import get_settings
from habit_tracker_api.db import get_engine
from habit_tracker_api.models import CheckIn, Color, Habit
from tests.factories import make_habit
from tests.migrations import alembic_config


def test_db_is_at_head_revision(session: Session, tmp_path: Path) -> None:
    head = ScriptDirectory.from_config(
        alembic_config(tmp_path / "unused.db")
    ).get_current_head()

    versions = session.scalars(text("SELECT version_num FROM alembic_version")).all()

    assert versions == [head]


def test_habit_max_level_check(session: Session) -> None:
    session.add(Habit(name="x", max_level=0, color=Color.RED, display_order=0))

    with pytest.raises(IntegrityError, match="ck_habit_max_level_positive"):
        session.commit()


def test_check_in_level_check(session: Session) -> None:
    habit = make_habit(session)
    session.add(CheckIn(habit_id=habit.id, check_in_date=date(2026, 1, 1), level=-1))

    with pytest.raises(IntegrityError, match="ck_check_in_level_non_negative"):
        session.commit()


def test_check_in_foreign_key(session: Session) -> None:
    # Only enforced when the copy is opened with the pragmas (foreign_keys=ON).
    session.add(CheckIn(habit_id=999, check_in_date=date(2026, 1, 1), level=1))

    with pytest.raises(IntegrityError, match="FOREIGN KEY constraint failed"):
        session.commit()


@pytest.mark.parametrize("run", [1, 2])
def test_each_test_has_its_own_db(
    run: int, engine: Engine, session: Session, tmp_path: Path
) -> None:
    _ = make_habit(session, name=f"run {run}")

    assert session.scalar(select(func.count()).select_from(Habit)) == 1
    assert engine.url.database == str(tmp_path / "test.db")


def test_client_and_session_share_the_db(client: TestClient, session: Session) -> None:
    response = client.post("/habits", json={"name": "Shared"})
    assert response.status_code == 201

    habit = session.get(Habit, response.json()["id"])

    assert habit is not None
    assert habit.name == "Shared"


@pytest.fixture
def clear_caches() -> Iterator[None]:
    get_settings.cache_clear()
    get_engine.cache_clear()
    yield
    if get_engine.cache_info().currsize:
        get_engine().dispose()
    get_settings.cache_clear()
    get_engine.cache_clear()


@pytest.mark.usefixtures("clear_caches")
def test_engine_is_built_on_first_use_and_cached(
    monkeypatch: pytest.MonkeyPatch, tmp_path: Path
) -> None:
    monkeypatch.setenv("HABITS_DATABASE_URL", f"sqlite:///{tmp_path}/lazy.db")

    engine = get_engine()

    assert engine.url.database is not None
    assert engine.url.database.endswith("lazy.db")
    assert get_engine() is engine


def test_import_reads_no_settings_and_builds_no_engine() -> None:
    # A fresh interpreter: in this process the caches may already be filled or cleared.
    code = (
        "import habit_tracker_api.main, habit_tracker_api.db as d; "
        "assert d.get_settings.cache_info().currsize == 0; "
        "assert d.get_engine.cache_info().currsize == 0"
    )
    env = os.environ | {"HABITS_DATABASE_URL": "sqlite:////nonexistent/dir/x.db"}

    result = subprocess.run(
        [sys.executable, "-c", code],
        check=False,
        env=env,
        capture_output=True,
        text=True,
    )

    assert result.returncode == 0, result.stderr

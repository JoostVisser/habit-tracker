import shutil
from collections.abc import Iterator
from pathlib import Path

import pytest
from alembic import command
from fastapi.testclient import TestClient
from sqlalchemy import Engine
from sqlalchemy.orm import Session

from habit_tracker_api.clock import server_today
from habit_tracker_api.db import create_db_engine, get_engine
from habit_tracker_api.device.service import create_device
from habit_tracker_api.main import app
from tests.clock import SERVER_TODAY
from tests.migrations import alembic_config


@pytest.fixture(scope="session")
def template_db(tmp_path_factory: pytest.TempPathFactory) -> Path:
    """A database built by the migrations, once per test session"""
    db = tmp_path_factory.mktemp("template") / "template.db"
    command.upgrade(alembic_config(db), "head")
    return db


@pytest.fixture
def fixed_server_date(client: TestClient) -> None:
    """The server's UTC date is SERVER_TODAY."""
    _ = client  # its teardown clears the override
    app.dependency_overrides[server_today] = lambda: SERVER_TODAY


@pytest.fixture
def engine(template_db: Path, tmp_path: Path) -> Iterator[Engine]:
    # The template is closed and not in WAL mode, so a file copy is complete.
    db = tmp_path / "test.db"
    _ = shutil.copyfile(template_db, db)
    engine = create_db_engine(f"sqlite:///{db}")
    yield engine
    engine.dispose()


@pytest.fixture
def session(engine: Engine) -> Iterator[Session]:
    with Session(engine) as session:
        yield session


@pytest.fixture
def client(session: Session, engine: Engine) -> Iterator[TestClient]:
    app.dependency_overrides[get_engine] = lambda: engine
    _, token = create_device(session, "TestDevice")
    with TestClient(app) as client:
        client.headers["Authorization"] = f"Bearer {token}"
        yield client
    app.dependency_overrides.clear()


@pytest.fixture
def unauthorized_client(engine: Engine) -> Iterator[TestClient]:
    app.dependency_overrides[get_engine] = lambda: engine
    with TestClient(app) as client:
        yield client
    app.dependency_overrides.clear()

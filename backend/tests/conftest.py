import shutil
from collections.abc import Iterator
from pathlib import Path

import pytest
from alembic import command
from alembic.config import Config
from fastapi.testclient import TestClient
from sqlalchemy import Engine
from sqlalchemy.orm import Session

from habit_tracker_api.db import create_db_engine, get_engine
from habit_tracker_api.main import app

BACKEND = Path(__file__).parents[1]


def alembic_config(db: Path) -> Config:
    """An Alembic config (from pyproject.toml) that migrates the given SQLite file"""
    cfg = Config(toml_file=str(BACKEND / "pyproject.toml"))
    # set_main_option interpolates "%"; pytest's tmp paths contain none.
    cfg.set_main_option("sqlalchemy.url", f"sqlite:///{db}")
    return cfg


@pytest.fixture(scope="session")
def template_db(tmp_path_factory: pytest.TempPathFactory) -> Path:
    """A database built by the migrations, once per test session"""
    db = tmp_path_factory.mktemp("template") / "template.db"
    command.upgrade(alembic_config(db), "head")
    return db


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
def client(engine: Engine) -> Iterator[TestClient]:
    app.dependency_overrides[get_engine] = lambda: engine
    with TestClient(app) as client:
        yield client
    app.dependency_overrides.clear()

"""Alembic config for test databases."""

from pathlib import Path

from alembic.config import Config

BACKEND = Path(__file__).parents[1]


def alembic_config(db: Path) -> Config:
    """An Alembic config (from pyproject.toml) that migrates the given SQLite file"""
    cfg = Config(toml_file=str(BACKEND / "pyproject.toml"))
    # set_main_option interpolates "%"; pytest's tmp paths contain none.
    cfg.set_main_option("sqlalchemy.url", f"sqlite:///{db}")
    return cfg

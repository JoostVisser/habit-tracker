from functools import lru_cache
from typing import ClassVar

from pydantic_settings import BaseSettings, SettingsConfigDict


class Settings(BaseSettings):
    # `.env` and the default database path resolve from the working directory: run from
    # `backend/` (the just recipes and CI do); a deployment sets `HABITS_DATABASE_URL`
    # to an absolute path.
    model_config: ClassVar[SettingsConfigDict] = SettingsConfigDict(
        env_prefix="HABITS_", env_file=".env"
    )
    database_url: str = "sqlite:///data/habits.db"


@lru_cache
def get_settings() -> Settings:
    """The settings, read from the environment on first use and cached"""
    return Settings()

from functools import lru_cache
from typing import ClassVar

from pydantic_settings import BaseSettings, SettingsConfigDict


class Settings(BaseSettings):
    model_config: ClassVar[SettingsConfigDict] = SettingsConfigDict(
        env_prefix="HABITS_", env_file=".env"
    )
    database_url: str = "sqlite:///data/habits.db"


@lru_cache
def get_settings() -> Settings:
    """The settings, read from the environment on first use and cached"""
    return Settings()

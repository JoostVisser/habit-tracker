from datetime import datetime
from enum import StrEnum
from typing import ClassVar

from pydantic import BaseModel, ConfigDict, Field
from pydantic.alias_generators import to_camel

from habit_tracker_api.models import Color


class Schema(BaseModel):
    model_config: ClassVar[ConfigDict] = ConfigDict(
        alias_generator=to_camel,
        validate_by_name=True,  # Python code may still use snake_case names
        from_attributes=True,  # build from SQLAlchemy objects
        frozen=True,
    )


class HabitStatus(StrEnum):
    """Which habits to list."""

    ACTIVE = "active"
    ARCHIVED = "archived"
    ALL = "all"


class HabitBase(Schema):
    name: str = Field(min_length=1)


class HabitCreate(HabitBase):
    model_config: ClassVar[ConfigDict] = ConfigDict(
        json_schema_extra={
            "examples": [
                {"name": "Read", "maxLevel": 2, "color": "blue"},
                {"name": "Floss"},
            ]
        }
    )

    max_level: int = Field(default=1, ge=1)
    color: Color | None = None


class HabitUpdate(Schema):
    model_config: ClassVar[ConfigDict] = ConfigDict(
        json_schema_extra={"examples": [{"name": "Read 20 pages"}, {"archived": True}]}
    )

    name: str | None = Field(default=None, min_length=1)
    max_level: int | None = Field(default=None, ge=1)
    color: Color | None = None
    archived: bool | None = None


class HabitRead(HabitBase):
    model_config: ClassVar[ConfigDict] = ConfigDict(
        json_schema_extra={
            "examples": [
                {
                    "id": 3,
                    "name": "Read",
                    "maxLevel": 2,
                    "color": "blue",
                    "createdAt": "2026-12-17T08:30:00Z",
                }
            ]
        }
    )

    id: int
    max_level: int
    color: Color
    created_at: datetime
    archived_at: datetime | None = Field(
        description="When the habit was archived; null while it is active."
    )


class Problem(BaseModel):
    """An error, as RFC 9457 problem details (ADR 0009). Request validation errors add `errors`."""

    model_config: ClassVar[ConfigDict] = ConfigDict(extra="allow")

    type: str = "about:blank"
    title: str
    status: int
    detail: str

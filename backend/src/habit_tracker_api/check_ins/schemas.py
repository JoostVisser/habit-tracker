import datetime as dt
from typing import ClassVar

from pydantic import ConfigDict, Field

from habit_tracker_api.schemas import Schema


class CheckInUpdate(Schema):
    model_config: ClassVar[ConfigDict] = ConfigDict(
        json_schema_extra={"examples": [{"level": 1}]}
    )

    level: int = Field(
        ge=0, description="0 undoes the check-in; at most the habit's maxLevel."
    )


class CheckInRead(Schema):
    model_config: ClassVar[ConfigDict] = ConfigDict(
        json_schema_extra={"examples": [{"date": "2026-12-18", "level": 1}]}
    )

    date: dt.date
    level: int

import datetime as dt
from typing import ClassVar

from pydantic import ConfigDict, Field
from pydantic.config import JsonDict

from habit_tracker_api.models import Color
from habit_tracker_api.schemas import Schema

HABIT_OVERVIEW_EXAMPLE: JsonDict = {
    "id": 3,
    "name": "Read",
    "maxLevel": 2,
    "color": "blue",
    "level": 1,
    "levels": [1, 2, 0, 1, 1, 2, 1],
    "currentStreak": 3,
}


class HabitOverview(Schema):
    model_config: ClassVar[ConfigDict] = ConfigDict(
        json_schema_extra={"examples": [HABIT_OVERVIEW_EXAMPLE]}
    )

    id: int
    name: str
    max_level: int
    color: Color
    level: int = Field(description="The level on `today`, capped at maxLevel.")
    levels: list[int] = Field(
        description="The capped levels of the `days` days ending at `today`, oldest first."
    )
    current_streak: int = Field(
        description=(
            "Consecutive days with a level of 1 or more, ending at `today`; "
            "while `today` has none yet, ending the day before."
        )
    )


class Overview(Schema):
    model_config: ClassVar[ConfigDict] = ConfigDict(
        json_schema_extra={
            "examples": [
                {"today": "2026-12-18", "days": 7, "habits": [HABIT_OVERVIEW_EXAMPLE]}
            ]
        }
    )

    today: dt.date
    days: int
    habits: list[HabitOverview] = Field(
        description="The active habits, in display order."
    )

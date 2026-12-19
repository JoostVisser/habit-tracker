import datetime as dt
from typing import ClassVar

from pydantic import ConfigDict, Field
from pydantic.config import JsonDict

from habit_tracker_api.models import Color
from habit_tracker_api.schemas import Schema

DETAIL_HABIT_EXAMPLE: JsonDict = {
    "id": 3,
    "name": "Read",
    "maxLevel": 2,
    "color": "blue",
}

DETAIL_STATS_EXAMPLE: JsonDict = {"currentStreak": 3, "longestStreak": 12}


class DetailHabit(Schema):
    model_config: ClassVar[ConfigDict] = ConfigDict(
        json_schema_extra={"examples": [DETAIL_HABIT_EXAMPLE]}
    )

    id: int
    name: str
    max_level: int
    color: Color
    archived_at: dt.datetime | None = Field(
        description="When the habit was archived; null while it is active."
    )


class DetailStats(Schema):
    model_config: ClassVar[ConfigDict] = ConfigDict(
        json_schema_extra={"examples": [DETAIL_STATS_EXAMPLE]}
    )

    current_streak: int = Field(
        description=(
            "Consecutive days with a level of 1 or more, ending at `today`; "
            "while `today` has none yet, ending the day before."
        )
    )
    longest_streak: int = Field(
        description=(
            "The longest run of consecutive days with a level of 1 or more, up to "
            "`today`, over all history; never less than currentStreak."
        )
    )


class HabitDetail(Schema):
    model_config: ClassVar[ConfigDict] = ConfigDict(
        json_schema_extra={
            "examples": [
                {
                    "today": "2026-12-18",
                    "from": "2026-12-12",
                    "to": "2026-12-18",
                    "habit": DETAIL_HABIT_EXAMPLE,
                    "stats": DETAIL_STATS_EXAMPLE,
                    "levels": [1, 2, 0, 1, 1, 2, 1],
                }
            ]
        }
    )

    today: dt.date
    # Not alias=: the type checker would then want from=/to= in the constructor.
    start: dt.date = Field(
        validation_alias="from",
        serialization_alias="from",
        description="First day of levels, included.",
    )
    end: dt.date = Field(
        validation_alias="to",
        serialization_alias="to",
        description="Last day of levels, included.",
    )
    habit: DetailHabit
    stats: DetailStats
    levels: list[int] = Field(
        description=(
            "The capped levels from `from` to `to`, oldest first; 0 without a check-in. "
            "Days after `today` show too, but never count for a streak."
        )
    )

from typing import ClassVar

from pydantic import BaseModel, ConfigDict
from pydantic.alias_generators import to_camel


class Schema(BaseModel):
    model_config: ClassVar[ConfigDict] = ConfigDict(
        alias_generator=to_camel,
        validate_by_name=True,  # Python code may still use snake_case names
        from_attributes=True,  # build from SQLAlchemy objects
        frozen=True,
    )


class Problem(BaseModel):
    """An error, as RFC 9457 problem details (ADR 0009). Request validation errors add `errors`."""

    model_config: ClassVar[ConfigDict] = ConfigDict(extra="allow")

    type: str = "about:blank"
    title: str
    status: int
    detail: str

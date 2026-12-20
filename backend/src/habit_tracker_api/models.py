from datetime import UTC, date, datetime
from enum import StrEnum
from typing import ClassVar, final, override

from sqlalchemy import (
    CheckConstraint,
    DateTime,
    Dialect,
    Enum,
    ForeignKey,
    Index,
    MetaData,
    TypeDecorator,
    UniqueConstraint,
    func,
    text,
)
from sqlalchemy.orm import DeclarativeBase, Mapped, mapped_column, relationship


class Color(StrEnum):
    """A hue name; each client draws it in its own shade (ADR 0008).

    Adding a hue needs no migration, but older clients must fall back on unknown names.
    """

    RED = "red"
    ORANGE = "orange"
    YELLOW = "yellow"
    GREEN = "green"
    TEAL = "teal"
    BLUE = "blue"
    PURPLE = "purple"
    PINK = "pink"


def enum_values(e: type[StrEnum]) -> list[str]:
    # SQLAlchemy stores enum names ("RED") by default; store the values ("red")
    # instead, so the database holds the same strings as the API.
    return [m.value for m in e]


@final
class UtcDateTime(TypeDecorator[datetime]):
    """Stores UTC without an offset (SQLite has no timezone type); reads it back as UTC-aware."""

    impl = DateTime
    cache_ok = True

    @override
    def process_bind_param(
        self, value: datetime | None, dialect: Dialect
    ) -> datetime | None:
        if value is None:
            return None
        if value.tzinfo is None:
            raise ValueError("naive datetime: give it a timezone")
        return value.astimezone(UTC).replace(tzinfo=None)

    @override
    def process_result_value(
        self, value: datetime | None, dialect: Dialect
    ) -> datetime | None:
        return None if value is None else value.replace(tzinfo=UTC)


class Base(DeclarativeBase):
    # Makes all Mapped[datetime] use UtcDateTime
    type_annotation_map: ClassVar[dict[type[datetime], type[UtcDateTime]]] = {
        datetime: UtcDateTime
    }

    # SQLite can't ALTER a constraint, so Alembic's batch mode rebuilds the table,
    # and for that every constraint needs a name. Never change these once a
    # migration exists: the names are stored in the database.
    metadata: ClassVar[MetaData] = MetaData(
        naming_convention={
            "ix": "ix_%(column_0_label)s",
            "uq": "uq_%(table_name)s_%(column_0_name)s",
            "ck": "ck_%(table_name)s_%(constraint_name)s",
            "fk": "fk_%(table_name)s_%(column_0_name)s_%(referred_table_name)s",
            "pk": "pk_%(table_name)s",
        }
    )


class TimestampMixin:
    # UTC: SQLite's CURRENT_TIMESTAMP is UTC, and values read back are naive.
    # onupdate only runs for ORM updates; a core upsert (the check-in PUT) must
    # set updated_at itself.
    created_at: Mapped[datetime] = mapped_column(server_default=func.now())
    updated_at: Mapped[datetime] = mapped_column(
        server_default=func.now(), onupdate=func.now()
    )


class Habit(TimestampMixin, Base):
    __tablename__: str = "habit"
    __table_args__: tuple[CheckConstraint] = (
        CheckConstraint("max_level >= 1", name="max_level_positive"),
    )

    id: Mapped[int] = mapped_column(primary_key=True)
    name: Mapped[str] = mapped_column()
    max_level: Mapped[int] = mapped_column()
    # 0..n-1, renumbered by PUT /habits/order. Deliberately not unique: SQLite
    # checks uniqueness per row, so renumbering would collide halfway.
    display_order: Mapped[int] = mapped_column()

    color: Mapped[Color] = mapped_column(Enum(Color, values_callable=enum_values))
    archived_at: Mapped[datetime | None] = mapped_column()

    check_ins: Mapped[list[CheckIn]] = relationship(back_populates="habit")


class CheckIn(TimestampMixin, Base):
    __tablename__: str = "check_in"
    # level <= habit.max_level can't be a CHECK (it spans two tables): the API
    # checks it on write, and reads cap the level at max_level (ADR 0006).
    __table_args__: tuple[CheckConstraint] = (
        CheckConstraint("level >= 0", name="level_non_negative"),
    )

    habit_id: Mapped[int] = mapped_column(ForeignKey("habit.id"), primary_key=True)
    check_in_date: Mapped[date] = mapped_column(primary_key=True)
    level: Mapped[int] = mapped_column()

    habit: Mapped[Habit] = relationship(back_populates="check_ins")


class Device(TimestampMixin, Base):
    __tablename__: str = "device"

    __table_args__: tuple[Index, UniqueConstraint] = (
        # Unique among active devices only (SQLite partial index), so a revoked
        # device's name can be reused.
        Index(
            "uq_device_name_active",
            "name",
            unique=True,
            sqlite_where=text("revoked_at IS NULL"),
        ),
        UniqueConstraint("device_token_hash"),
    )

    id: Mapped[int] = mapped_column(primary_key=True)
    name: Mapped[str] = mapped_column()
    device_token_hash: Mapped[str] = mapped_column()
    revoked_at: Mapped[datetime | None] = mapped_column()

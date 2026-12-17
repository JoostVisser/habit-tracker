from collections.abc import Iterator
from functools import lru_cache
from typing import Annotated

from fastapi import Depends
from sqlalchemy import Engine, create_engine, event
from sqlalchemy.engine.interfaces import DBAPIConnection
from sqlalchemy.orm import Session
from sqlalchemy.pool import ConnectionPoolEntry

from habit_tracker_api.config import get_settings


def create_db_engine(url: str) -> Engine:
    """Creates the SQLAlchemy database engine"""
    engine = create_engine(url)
    event.listen(engine, "connect", _sqlite_pragmas)
    return engine


# PRAGMAs are per connection, so they run on every new one from the pool.
# foreign_keys: SQLite ignores FOREIGN KEY constraints unless this is on.
# WAL + NORMAL: reads don't wait for writes (see docs/architecture.md).
def _sqlite_pragmas(dbapi_conn: DBAPIConnection, _record: ConnectionPoolEntry) -> None:
    cur = dbapi_conn.cursor()
    cur.execute("PRAGMA foreign_keys=ON")
    cur.execute("PRAGMA journal_mode=WAL")
    cur.execute("PRAGMA synchronous=NORMAL")
    cur.close()


# Built on first use, not at import, so the settings of that moment count. Tests
# override this dependency to point the app at their own database.
@lru_cache
def get_engine() -> Engine:
    return create_db_engine(get_settings().database_url)


def get_session(engine: Annotated[Engine, Depends(get_engine)]) -> Iterator[Session]:
    with Session(engine) as session:
        yield session


SessionDep = Annotated[Session, Depends(get_session)]

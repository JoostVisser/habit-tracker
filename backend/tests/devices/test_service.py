import hashlib
import re

import pytest
from sqlalchemy import text
from sqlalchemy.orm import Session

from habit_tracker_api.device import service
from habit_tracker_api.errors import NotFoundError, UnprocessableError

TOKEN = re.compile(r"^ht_[A-Za-z0-9_-]{43}$")


def test_token_is_prefixed_url_safe_and_256_bits() -> None:
    token, token_hash = service._generate_token()  # pyright: ignore[reportPrivateUsage]

    assert TOKEN.match(token)
    assert token_hash == hashlib.sha256(token.encode()).hexdigest()


def test_two_tokens_differ() -> None:
    first, first_hash = service._generate_token()  # pyright: ignore[reportPrivateUsage]
    second, second_hash = service._generate_token()  # pyright: ignore[reportPrivateUsage]

    assert first != second
    assert first_hash != second_hash


def test_database_holds_the_hash_never_the_token(session: Session) -> None:
    device, token = service.create_device(session, "panel")

    row = session.execute(text("SELECT * FROM device")).one()
    assert token not in [str(value) for value in row]
    assert device.device_token_hash == hashlib.sha256(token.encode()).hexdigest()
    assert token not in repr(device)


def test_two_devices_never_share_a_hash(session: Session) -> None:
    first, _ = service.create_device(session, "panel")
    second, _ = service.create_device(session, "watch")

    assert first.device_token_hash != second.device_token_hash


def test_find_by_token(session: Session) -> None:
    device, token = service.create_device(session, "panel")

    assert service.find_device_by_token(session, token) == device
    assert service.find_device_by_token(session, token + "x") is None


def test_revoked_token_is_not_found(session: Session) -> None:
    device, token = service.create_device(session, "panel")

    _ = service.revoke_device(session, device.id)

    assert device.revoked_at is not None
    assert service.find_device_by_token(session, token) is None


def test_revoking_twice_is_unprocessable(session: Session) -> None:
    device, _ = service.create_device(session, "panel")
    _ = service.revoke_device(session, device.id)

    with pytest.raises(UnprocessableError, match="already been revoked"):
        _ = service.revoke_device(session, device.id)


def test_duplicate_active_name_is_unprocessable(session: Session) -> None:
    _ = service.create_device(session, "panel")

    with pytest.raises(UnprocessableError, match="already exists"):
        _ = service.create_device(session, " panel ")


def test_name_of_a_revoked_device_can_be_reused(session: Session) -> None:
    old, _ = service.create_device(session, "panel")
    _ = service.revoke_device(session, old.id)

    new, _ = service.create_device(session, "panel")

    assert new.id != old.id
    assert service.resolve_device(session, "panel") == new


def test_unique_index_catches_a_race(
    session: Session, monkeypatch: pytest.MonkeyPatch
) -> None:
    """The partial unique index is the real guard when the name check misses."""
    _ = service.create_device(session, "panel")

    def not_found(*_args: object) -> None:
        return None

    monkeypatch.setattr(service, "find_device_by_name", not_found)

    with pytest.raises(UnprocessableError, match="already exists"):
        _ = service.create_device(session, "panel")


@pytest.mark.parametrize("name", ["", "   ", "42"])
def test_empty_or_numeric_name_is_unprocessable(session: Session, name: str) -> None:
    with pytest.raises(UnprocessableError, match="non-empty and not all digits"):
        _ = service.create_device(session, name)


def test_resolve_by_id_or_name(session: Session) -> None:
    device, _ = service.create_device(session, "panel")

    assert service.resolve_device(session, str(device.id)) == device
    assert service.resolve_device(session, "panel") == device


def test_resolve_unknown_is_not_found(session: Session) -> None:
    with pytest.raises(NotFoundError, match="No active device named 'nope'"):
        _ = service.resolve_device(session, "nope")
    with pytest.raises(NotFoundError, match="Device 999 not found"):
        _ = service.resolve_device(session, "999")


def test_list_holds_every_device(session: Session) -> None:
    first, _ = service.create_device(session, "panel")
    second, _ = service.create_device(session, "watch")
    _ = service.revoke_device(session, first.id)

    assert service.list_devices(session) == [first, second]

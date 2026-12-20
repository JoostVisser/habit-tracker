import hashlib
import secrets
from datetime import UTC, datetime

from sqlalchemy import and_, select
from sqlalchemy.exc import IntegrityError
from sqlalchemy.orm import Session

from habit_tracker_api.errors import NotFoundError, UnprocessableError
from habit_tracker_api.models import Device

DEFAULT_ENTROPY = 32


def create_device(session: Session, name: str) -> tuple[Device, str]:
    """Creates a new device with a unique bearer token.

    Returns:
        device [Device]: the new device that was made.
        token [str]: the unique token to be used as bearer token.

    Raises:
        UnprocessableError when an active device already exists.
    """
    name = name.strip()
    if not name or name.isdecimal():
        raise UnprocessableError("A device name must be non-empty and not all digits.")

    if find_device_by_name(session, name) is not None:
        raise UnprocessableError(f"An active device named '{name}' already exists.")

    token, token_hash = _generate_token()
    device = Device(name=name, device_token_hash=token_hash, revoked_at=None)
    session.add(device)

    try:
        session.commit()
    except IntegrityError as exc:
        # The partial unique index is the real guard: this catches a second
        # active device with this name made between the check above and the commit.
        session.rollback()
        raise UnprocessableError(
            f"An active device named '{name}' already exists."
        ) from exc

    return device, token


def get_device(session: Session, device_id: int) -> Device:
    """Gets the device by id."""
    device = session.get(Device, device_id)
    if device is None:
        raise NotFoundError(f"Device {device_id} not found.")
    return device


def find_device_by_name(session: Session, name: str) -> Device | None:
    """Finds any non-revoked devices with given name, or None if none are found."""
    return session.scalar(
        select(Device).where(and_(Device.name == name, Device.revoked_at.is_(None)))
    )


def find_device_by_token(session: Session, token: str) -> Device | None:
    """Finds any non-revoked devices with given token, or None if none are found."""
    return session.scalar(
        select(Device).where(
            Device.device_token_hash == _hash_token(token),
            Device.revoked_at.is_(None),
        )
    )


def resolve_device(session: Session, ref: str) -> Device:
    """A device by numeric id, or by name among active devices."""
    ref = ref.strip()
    if ref.isdecimal():
        return get_device(session, int(ref))
    device = find_device_by_name(session, ref)
    if device is None:
        raise NotFoundError(f"No active device named '{ref}'.")
    return device


def revoke_device(session: Session, device_id: int) -> Device:
    """Revokes a device by id"""
    device = get_device(session, device_id)

    if device.revoked_at is not None:
        raise UnprocessableError(f"Device '{device.name}' has already been revoked.")

    device.revoked_at = datetime.now(UTC)
    session.commit()
    return device


def list_devices(session: Session) -> list[Device]:
    """Returns all devices, revoked and unrevoked."""
    return list(session.scalars(select(Device).order_by(Device.id)))


def _generate_token() -> tuple[str, str]:
    """Generates a device bearer token and a hexdigest of the respective sha256 hash"""
    token = "ht_" + secrets.token_urlsafe(DEFAULT_ENTROPY)
    token_hash = _hash_token(token)
    return token, token_hash


def _hash_token(token: str) -> str:
    """Hashes the input token with SHA256 and returns a hexdigest"""
    return hashlib.sha256(token.encode()).hexdigest()

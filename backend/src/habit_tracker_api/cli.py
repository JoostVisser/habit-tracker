from collections.abc import Generator
from contextlib import contextmanager
from typing import Annotated

import typer
from rich.console import Console
from rich.markup import escape
from rich.table import Table
from sqlalchemy.orm import Session

from habit_tracker_api.db import get_engine
from habit_tracker_api.device.service import (
    create_device,
    list_devices,
    resolve_device,
    revoke_device,
)
from habit_tracker_api.errors import NotFoundError, UnprocessableError

app = typer.Typer()
device_app = typer.Typer()
app.add_typer(device_app, name="device")


# No emoji codes or auto-highlighting: device names are shown as typed.
console = Console(emoji=False, highlight=False)


def main():
    """Main entry point of the CLI"""
    app()


@device_app.command("create")
def create_command(
    name: Annotated[str, typer.Argument(help="Unique name of the device")],
):
    """Creates a new bearer token for given device."""
    try:
        with _session() as session:
            device, token = create_device(session, name)
            console.print(
                f"[bold green]Success[/bold green]! New token for '{escape(device.name)}'."
            )
            console.print()
            console.print(f"Device {device.id} ({escape(device.name)})")
    except UnprocessableError as exc:
        console.print(escape(str(exc)))
        raise typer.Exit(1) from exc
    # Plain print: rich would soft-wrap the token in a narrow terminal.
    print(f"Token: {token}")
    console.print()
    console.print("Store it now, [bold]it can't ever be shown again.[/bold]")
    console.print("Used for HTTP header authorization:")
    console.print("  [bold]Authorization:[/bold] Bearer <token>")


@device_app.command("list")
def list_command():
    """List all devices inside the database"""
    with _session() as session:
        devices = list_devices(session)
        if not devices:
            console.print("No devices currently found in the database.")
            raise typer.Exit()
        table = Table("id", "Name", "Created", "Revoked")
        for device in devices:
            table.add_row(
                str(device.id),
                escape(device.name),
                f"{device.created_at:%Y-%m-%d %H:%M}",
                str(device.revoked_at is not None),
            )
        console.print(table)


@device_app.command("revoke")
def revoke_command(
    device_ref: Annotated[
        str,
        typer.Argument(
            help="Name or ID of the device whose token needs to be revoked",
            metavar="ID|NAME",
        ),
    ],
):
    """Revoke a device by id or active name."""
    console.print(f"Revoking device '{escape(device_ref)}'...")
    try:
        with _session() as session:
            target = resolve_device(session, device_ref)
            _ = revoke_device(session, target.id)
            name = str(target.name)
    except (NotFoundError, UnprocessableError) as exc:
        console.print(escape(str(exc)))
        raise typer.Exit(1) from exc

    console.print(
        f"[bold green]Success![/bold green] Device '{escape(name)}' has been revoked."
    )


@contextmanager
def _session() -> Generator[Session]:
    with Session(get_engine()) as session:
        yield session


if __name__ == "__main__":
    main()

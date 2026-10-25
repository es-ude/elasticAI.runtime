#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = [
#     "pyserial>=3.5",
#     "typer>=0.12",
# ]
# ///
"""Command line tool to remote control an elastic-node over USB.

The elastic-node has to run the firmware from `../firmware` (or any firmware that
implements the USB protocol of `python_utils/usb-protocol`).
"""

import sys
import time
from collections.abc import Iterator
from contextlib import contextmanager
from enum import Enum
from pathlib import Path
from typing import Annotated

import serial
import typer

try:
    from elasticai.usbprotocol import (
        EnV5RecommendedRemoteControlProtocol,
        get_env5_port,
    )
except ImportError:  # not installed, use the sources in this repository
    sys.path.insert(
        0, str(Path(__file__).resolve().parents[3] / "python_utils" / "usb-protocol")
    )
    from elasticai.usbprotocol import (
        EnV5RecommendedRemoteControlProtocol,
        get_env5_port,
    )

MCU_LEDS = (1, 2, 3)
FPGA_LEDS = (1, 2, 3, 4)
SKELETON_ID_BYTES = 16
# ID of the echo server (examples/bitfiles/env5_bitfiles/echo)
ECHO_SERVER_ID = "240823ECHOSERVER"
# size of the echo buffer of the echo server
ECHO_SERVER_BYTES = 64

app = typer.Typer(
    help="Remote control an elastic-node over USB.",
    no_args_is_help=True,
    add_completion=False,
)

fpga_app = typer.Typer(
    help="Control the FPGA: power, LEDs, bitfile ID, echo test and deployment.",
    no_args_is_help=True,
)
app.add_typer(fpga_app, name="fpga")

mcu_app = typer.Typer(
    help="Control the MCU: LEDs and the flash.",
    no_args_is_help=True,
)
app.add_typer(mcu_app, name="mcu")


class State(str, Enum):
    on = "on"
    off = "off"


class Connection:
    """Serial port selected with `--port`, opened when a command needs it."""

    def __init__(self, port: str | None):
        self.port = port

    def open(self) -> serial.Serial:
        port = self.port or get_env5_port()
        if port is None:
            typer.echo("no elastic-node found, connect it or pass --port", err=True)
            raise typer.Exit(1)
        return serial.Serial(port, 115200, timeout=10)


@app.callback()
def main(
    ctx: typer.Context,
    port: Annotated[
        str | None,
        typer.Option(
            "--port", "-p", help="Serial port of the elastic-node (default: detect it)."
        ),
    ] = None,
) -> None:
    ctx.obj = Connection(port)


@contextmanager
def connect(ctx: typer.Context) -> Iterator[EnV5RecommendedRemoteControlProtocol]:
    """Opens the connection for the duration of a command."""
    with ctx.obj.open() as device:
        yield EnV5RecommendedRemoteControlProtocol(device)


def parse_int(value: str | int) -> int:
    """Accepts decimal and prefixed numbers such as 0x1000, defaults arrive as int."""
    if isinstance(value, int):
        return value
    try:
        return int(value, 0)
    except ValueError:
        raise typer.BadParameter(f"'{value}' is not a number")


AddressOption = Annotated[
    int,
    typer.Option(
        "--address",
        "-a",
        parser=parse_int,
        metavar="ADDRESS",
        help="Flash start address, decimal or hexadecimal (0x...).",
    ),
]


@fpga_app.command("on")
def fpga_on(ctx: typer.Context) -> None:
    """Power the FPGA on."""
    with connect(ctx) as remote:
        remote.fpga_power(True)


@fpga_app.command("off")
def fpga_off(ctx: typer.Context) -> None:
    """Power the FPGA off."""
    with connect(ctx) as remote:
        remote.fpga_power(False)


@mcu_app.command("led")
def led(
    ctx: typer.Context,
    state: State,
    leds: Annotated[
        list[int],
        typer.Option(
            "--led",
            "-l",
            min=1,
            max=3,
            help="MCU LED (1 to 3) to switch on, can be repeated. Default: all. "
            "All other LEDs are switched off.",
        ),
    ] = list(MCU_LEDS),
) -> None:
    """Switch the MCU LEDs on or off."""
    with connect(ctx) as remote:
        # The protocol always sends the state of all LEDs: "off" switches all of them off.
        remote.mcu_leds(*[state is State.on and number in leds for number in MCU_LEDS])


def parse_bytes(value: str) -> bytes:
    """Accepts hexadecimal bytes such as "FF FE", "0xFF,0xFE" or "fffe"."""
    cleaned = value.replace("0x", " ").replace(",", " ")
    try:
        return bytes.fromhex(cleaned)
    except ValueError:
        raise typer.BadParameter(f"'{value}' is not a list of hexadecimal bytes")


def format_bytes(data: bytes) -> str:
    return " ".join(f"{byte:02X}" for byte in data)


@fpga_app.command("led")
def fpga_led(
    ctx: typer.Context,
    state: State,
    leds: Annotated[
        list[int],
        typer.Option(
            "--led",
            "-l",
            min=1,
            max=4,
            help="FPGA LED (1 to 4) to switch on, can be repeated. Default: all. "
            "All other LEDs are switched off.",
        ),
    ] = list(FPGA_LEDS),
) -> None:
    """Switch the FPGA LEDs on or off (the FPGA needs a bitfile with the middleware)."""
    with connect(ctx) as remote:
        remote.fpga_leds(
            *[state is State.on and number in leds for number in FPGA_LEDS]
        )


@fpga_app.command("id")
def fpga_id(ctx: typer.Context) -> None:
    """Read the 16 byte ID of the bitfile on the FPGA (the FPGA must be powered on)."""
    with connect(ctx) as remote:
        skeleton_id = bytes(remote.read_skeleton_id())
    text = skeleton_id.decode("ascii", errors="replace")
    typer.echo(f"{format_bytes(skeleton_id)}  ({text})")


@fpga_app.command("echo")
def fpga_echo(
    ctx: typer.Context,
    data: Annotated[
        str,
        typer.Argument(
            parser=parse_bytes,
            metavar="[BYTES]",
            help="Hexadecimal bytes to send, e.g. 'FF FE 00 01'. "
            f"At most {ECHO_SERVER_BYTES}. Default: 16 test bytes.",
        ),
    ] = "FF FE FD FC 00 01 02 03 DC DD 1F FC FF FE FD FC",
) -> None:
    """Send bytes to the echo server on the FPGA and check that they come back.

    Needs the echo server bitfile (examples/bitfiles/env5_bitfiles/echo) in the flash and the
    FPGA powered on.
    """
    payload = data if isinstance(data, bytes) else parse_bytes(data)
    if not 0 < len(payload) <= ECHO_SERVER_BYTES:
        raise typer.BadParameter(
            f"send between 1 and {ECHO_SERVER_BYTES} bytes", param_hint="BYTES"
        )

    with connect(ctx) as remote:
        chunk_size = remote.get_chunk_size_for_flash()
        result = bytes(
            remote.inference_with_data(chunk_size, bytearray(payload), len(payload))
        )
    typer.echo(f"sent:     {format_bytes(payload)}")
    typer.echo(f"received: {format_bytes(result)}")
    if result != payload:
        typer.echo("mismatch", err=True)
        raise typer.Exit(1)
    typer.echo("OK")


@fpga_app.command("deploy")
def fpga_deploy(
    ctx: typer.Context,
    address: AddressOption = 0,
    skeleton_id: Annotated[
        str,
        typer.Option(
            "--id",
            help=f"Expected ID of the bitfile: {SKELETON_ID_BYTES} characters "
            f"or hexadecimal bytes.",
        ),
    ] = ECHO_SERVER_ID,
) -> None:
    """Load the bitfile at a flash address into the FPGA and check its ID.

    The FPGA must be powered on and run a bitfile that supports multiboot.
    """
    expected = skeleton_id.encode("ascii")
    if len(expected) != SKELETON_ID_BYTES:
        expected = parse_bytes(skeleton_id)
    if len(expected) != SKELETON_ID_BYTES:
        raise typer.BadParameter(
            f"the ID needs {SKELETON_ID_BYTES} bytes", param_hint="--id"
        )

    with connect(ctx) as remote:
        deployed = remote.deploy_model(address, bytearray(expected))
    if not deployed:
        typer.echo(f"deployment from {address:#x} failed or the ID differs", err=True)
        raise typer.Exit(1)
    typer.echo(f"deployed the bitfile from {address:#x}, ID matches")


@mcu_app.command("write")
def write(
    ctx: typer.Context,
    file: Annotated[
        Path,
        typer.Argument(
            exists=True,
            dir_okay=False,
            readable=True,
            help="File to write, e.g. a .bin bitfile.",
        ),
    ],
    address: AddressOption = 0,
    verify: Annotated[
        bool, typer.Option(help="Read the data back and compare it.")
    ] = False,
    power_on: Annotated[
        bool, typer.Option(help="Power the FPGA on afterwards.")
    ] = False,
) -> None:
    """Write a file to the flash.

    The address must be aligned to a flash sector, because the sectors are erased before writing.
    """
    data = file.read_bytes()
    if not data:
        typer.echo(f"{file} is empty", err=True)
        raise typer.Exit(1)

    with connect(ctx) as remote:
        # The FPGA must not access the flash while it is written.
        remote.fpga_power(False)
        chunk_size = remote.get_chunk_size_for_flash()

        typer.echo(
            f"writing {len(data)} bytes from {file} to flash address {address:#x} ..."
        )
        start = time.monotonic()
        remote.send_data_to_flash(address, bytearray(data), chunk_size)
        typer.echo(f"written in {time.monotonic() - start:.1f} s")

        if verify:
            typer.echo("verifying ...")
            read_back = bytes(
                remote.read_data_from_flash(address, len(data), chunk_size)
            )
            if read_back[: len(data)] != data:
                typer.echo(
                    "verification failed: the flash content differs from the file",
                    err=True,
                )
                raise typer.Exit(1)
            typer.echo("verification OK")

        if power_on:
            remote.fpga_power(True)
            typer.echo("FPGA powered on")


@mcu_app.command("read")
def read(
    ctx: typer.Context,
    file: Annotated[
        Path,
        typer.Argument(
            dir_okay=False, writable=True, help="File to write the data to."
        ),
    ],
    size: Annotated[
        int,
        typer.Option(
            "--size",
            "-s",
            parser=parse_int,
            metavar="BYTES",
            help="Number of bytes to read, e.g. the size of the bitfile.",
        ),
    ],
    address: AddressOption = 0,
) -> None:
    """Read data from the flash to a file."""
    if size <= 0:
        raise typer.BadParameter("size must be greater than 0", param_hint="--size")

    with connect(ctx) as remote:
        remote.fpga_power(False)
        chunk_size = remote.get_chunk_size_for_flash()

        typer.echo(f"reading {size} bytes from flash address {address:#x} ...")
        start = time.monotonic()
        data = bytes(remote.read_data_from_flash(address, size, chunk_size))[:size]
        file.write_bytes(data)
        typer.echo(
            f"{len(data)} bytes written to {file} in {time.monotonic() - start:.1f} s"
        )


if __name__ == "__main__":
    app()

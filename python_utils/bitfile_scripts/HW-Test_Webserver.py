from io import BytesIO
from pathlib import Path

from flask import Flask, request, send_file

app: Flask = Flask(__name__)

# Bitfiles are built with examples/bitfiles/env5_bitfiles/blink/src/build.sh
bin_file_source_dir: Path = (
    Path(__file__).resolve().parents[2] / "examples/bitfiles/env5_bitfiles/blink/xc7s50"
)
FAST_BITFILE = "led_blink_2hz.bin"
SLOW_BITFILE = "led_blink_1hz.bin"


def print_bytearray(arr: bytes):
    print("0x" + " 0x".join("%02X" % b for b in arr))


def read_slice(position: int, filename: Path, max_length: int = 512) -> bytes:
    with open(filename, "rb") as file:
        file.seek(position * max_length, 0)
        chunk: bytes = file.read(max_length)
    return chunk


def send_chunk(bitfile: str):
    chunk_size = request.args.get("chunkMaxSize", type=int)
    chunk_number = request.args.get("chunkNumber", type=int)
    path = bin_file_source_dir / bitfile
    if not path.is_file():
        return (
            f"{path} not found, build it with "
            "examples/bitfiles/env5_bitfiles/blink/src/build.sh\n",
            404,
        )

    buffer = BytesIO()
    buffer.write(read_slice(chunk_number, path, chunk_size))
    buffer.seek(0)
    return send_file(
        buffer,
        as_attachment=True,
        download_name="bitfile.bin",
        mimetype="application/octet-stream",
    )


@app.route("/getfast")
def get_file_fast():
    return send_chunk(FAST_BITFILE)


@app.route("/getslow")
def get_file_slow():
    return send_chunk(SLOW_BITFILE)


@app.route("/check")
def check_server_available():
    return "AVAILABLE\0"


if __name__ == "__main__":
    app.run(host="0.0.0.0", debug=True)

import subprocess
import struct
import select
import os
import sys
import time
from pathlib import Path

image = bytearray(
    Path("build/application_b.img").read_bytes()
)

corrupt = "--corrupt" in sys.argv

if corrupt:
    image[-1] ^= 1

process = subprocess.Popen(
    [
        "qemu-system-arm",
        "-M", "mps2-an385",
        "-display", "none",
        "-monitor", "none",
        "-serial", "stdio",
        "-kernel", "build/bootloader.elf",
        "-device",
        "loader,file=build/application_a.img,"
        "addr=0x10000,force-raw=on"
    ],
    stdin=subprocess.PIPE,
    stdout=subprocess.PIPE,
    stderr=subprocess.STDOUT,
    bufsize=0
)

def wait_for(token, timeout=10, echo=True):
    received = bytearray()
    deadline = time.monotonic() + timeout

    while time.monotonic() < deadline:
        remaining = deadline - time.monotonic()

        ready, _, _ = select.select(
            [process.stdout], [], [], remaining
        )

        if not ready:
            break

        data = os.read(process.stdout.fileno(), 1)

        if not data:
            raise RuntimeError("QEMU exited unexpectedly")

        received.extend(data)

        if echo:
            sys.stdout.buffer.write(data)
            sys.stdout.buffer.flush()

        if received.endswith(token):
            return

    raise TimeoutError(f"Waiting for {token!r}")

def send(data):
    process.stdin.write(data)
    process.stdin.flush()

try:
    wait_for(b"Application memory initialized OK")

    # Request firmware installation
    send(b"i")
    wait_for(b"UPDATE READY\r\n")

    # Send length followed by firmware bytes
    packet = struct.pack("<I", len(image)) + image

    print(f"\nTransferring {len(image)} bytes...")

    for value in packet:
        send(bytes([value]))
        wait_for(b"\x06", echo=False)

    if corrupt:
        wait_for(b"UPDATE REJECTED")
        wait_for(b"Application A started!")

        print("\nPASS: Corrupted update rejected")

    else:
        wait_for(b"UPDATE COMPLETE")
        wait_for(b"Application B started!")
        wait_for(b"Application memory initialized OK")

        send(b"c")
        wait_for(b"Firmware B confirmed!")

        send(b"r")
        wait_for(b"Slot B is confirmed")
        wait_for(b"Application B started!")

        print("\nPASS: Firmware installed and confirmed")

finally:
    process.terminate()

    try:
        process.wait(timeout=3)
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait()

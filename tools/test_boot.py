import json
import os
import select
import socket
import struct
import subprocess
import tempfile
import time
import unittest
from contextlib import contextmanager
from pathlib import Path


IMAGE_A = Path("build/application_a.img")
IMAGE_B = Path("build/application_b.img")


class Emulator:
    def __init__(self, process, qmp_path):
        self.process = process
        self.qmp_path = qmp_path
        self.log = bytearray()

    def wait_for(self, token, timeout=10):
        received = bytearray()
        deadline = time.monotonic() + timeout

        while time.monotonic() < deadline:
            remaining = max(0, deadline - time.monotonic())

            ready, _, _ = select.select(
                [self.process.stdout], [], [],
                remaining
            )

            if not ready:
                break

            data = os.read(
                self.process.stdout.fileno(), 1
            )

            if not data:
                raise RuntimeError("QEMU exited")

            received.extend(data)

            if data != b"\x06":
                self.log.extend(data)

            if received.endswith(token):
                return

        raise AssertionError(
            f"Waiting for {token!r}\n"
            f"UART log:\n"
            f"{self.log.decode(errors='replace')}"
        )

    def send(self, data):
        self.process.stdin.write(data)
        self.process.stdin.flush()

    def send_packet(self, data):
        for value in data:
            self.send(bytes([value]))
            self.wait_for(b"\x06")

    def reset(self):
        with socket.socket(socket.AF_UNIX) as sock:
            sock.settimeout(5)
            sock.connect(self.qmp_path)

            with sock.makefile("rb") as stream:

                # Read QMP greeting
                stream.readline()

                for command in (
                    "qmp_capabilities",
                    "system_reset"
                ):
                    request = json.dumps(
                        {"execute": command}
                    )

                    sock.sendall(
                        request.encode() + b"\n"
                    )

                    while True:
                        line = stream.readline()

                        if not line:
                            raise RuntimeError(
                                "QMP disconnected"
                            )

                        response = json.loads(line)

                        if "error" in response:
                            raise RuntimeError(response)

                        if "return" in response:
                            break


@contextmanager
def emulator(slot_a=None, slot_b=None):
    with tempfile.TemporaryDirectory() as directory:

        qmp_path = str(Path(directory) / "qmp.sock")

        command = [
            "qemu-system-arm",
            "-M", "mps2-an385",
            "-display", "none",
            "-monitor", "none",
            "-serial", "stdio",
            "-qmp",
            f"unix:{qmp_path},server=on,wait=off",
            "-kernel", "build/bootloader.elf"
        ]

        if slot_a is not None:
            command += [
                "-device",
                f"loader,file={slot_a},"
                "addr=0x10000,force-raw=on"
            ]

        if slot_b is not None:
            command += [
                "-device",
                f"loader,file={slot_b},"
                "addr=0x90000,force-raw=on"
            ]

        process = subprocess.Popen(
            command,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            bufsize=0
        )

        try:
            yield Emulator(process, qmp_path)

        finally:
            process.terminate()

            try:
                process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()

            process.stdin.close()
            process.stdout.close()


def begin_install(vm):
    vm.wait_for(b"Application memory initialized OK")
    vm.send(b"i")
    vm.wait_for(b"UPDATE READY\r\n")


def install(vm, image):
    begin_install(vm)

    vm.send_packet(
        struct.pack("<I", len(image)) + image
    )


class BootloaderTests(unittest.TestCase):

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)

    def save_image(self, name, data):
        path = Path(self.temp.name) / name
        path.write_bytes(data)
        return path

    def corrupted_image(self, source, name):
        data = bytearray(source.read_bytes())
        data[-1] ^= 1
        return self.save_image(name, data)

    def test_normal_boot(self):
        with emulator(IMAGE_A, IMAGE_B) as vm:
            vm.wait_for(b"Application A started!")
            vm.wait_for(
                b"Application memory initialized OK"
            )

    def test_corrupted_primary(self):
        bad = self.corrupted_image(
            IMAGE_A, "bad_a.img"
        )

        with emulator(bad, IMAGE_B) as vm:
            vm.wait_for(b"CRC32 mismatch")
            vm.wait_for(b"Application B started!")

    def test_no_valid_firmware(self):
        bad_a = self.corrupted_image(
            IMAGE_A, "bad_a.img"
        )
        bad_b = self.corrupted_image(
            IMAGE_B, "bad_b.img"
        )

        with emulator(bad_a, bad_b) as vm:
            vm.wait_for(
                b"No valid firmware available!"
            )

            self.assertNotIn(
                b"Application A started!", vm.log
            )
            self.assertNotIn(
                b"Application B started!", vm.log
            )

    def test_invalid_metadata(self):
        cases = [
            (0, 0, b"Invalid magic number"),
            (4, 0, b"Invalid firmware version"),
            (8, 0xFFFFFFFF, b"Invalid image size")
        ]

        for offset, value, expected in cases:
            with self.subTest(offset=offset):
                data = bytearray(IMAGE_A.read_bytes())

                struct.pack_into(
                    "<I", data, offset, value
                )

                bad = self.save_image(
                    "bad_header.img", data
                )

                with emulator(bad, IMAGE_B) as vm:
                    vm.wait_for(expected)
                    vm.wait_for(
                        b"Application B started!"
                    )

    def test_successful_update(self):
        with emulator(IMAGE_A) as vm:
            install(vm, IMAGE_B.read_bytes())

            vm.wait_for(b"UPDATE COMPLETE")
            vm.wait_for(b"Application B started!")
            vm.wait_for(
                b"Application memory initialized OK"
            )

            vm.send(b"c")
            vm.wait_for(b"Firmware B confirmed!")

            vm.send(b"r")
            vm.wait_for(b"Slot B is confirmed")
            vm.wait_for(b"Application B started!")

    def test_corrupted_update(self):
        data = bytearray(IMAGE_B.read_bytes())
        data[-1] ^= 1

        with emulator(IMAGE_A) as vm:
            install(vm, data)

            vm.wait_for(b"CRC32 mismatch")
            vm.wait_for(b"UPDATE REJECTED")
            vm.wait_for(b"Application A started!")

    def test_trial_rollback(self):
        with emulator(IMAGE_A) as vm:
            install(vm, IMAGE_B.read_bytes())

            vm.wait_for(b"Application B started!")
            vm.wait_for(
                b"Application memory initialized OK"
            )

            # Reset without confirmation
            vm.send(b"r")

            vm.wait_for(b"Rolling back to Slot A")
            vm.wait_for(b"Application A started!")

    def test_interrupted_transfer(self):
        image = IMAGE_B.read_bytes()

        positions = [0, 16, 256, len(image) - 1]

        for position in positions:
            with self.subTest(position=position):
                with emulator(IMAGE_A) as vm:
                    begin_install(vm)

                    vm.send_packet(
                        struct.pack("<I", len(image))
                    )

                    # Send only part of the firmware
                    vm.send_packet(image[:position])

                    # Inject a processor reset
                    vm.reset()

                    vm.wait_for(
                        b"Previously rejected update"
                    )
                    vm.wait_for(
                        b"Application A started!"
                    )

    def test_oversized_transfer(self):
        with emulator(IMAGE_A) as vm:
            begin_install(vm)

            vm.send_packet(
                struct.pack("<I", 0xFFFFFFFF)
            )

            vm.wait_for(b"Invalid transfer length")
            vm.wait_for(b"UPDATE REJECTED")
            vm.wait_for(b"Application A started!")


if __name__ == "__main__":
    unittest.main(verbosity=2)

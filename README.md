
# Bare-Metal ARM Bootloader

A custom bare-metal bootloader for the ARM Cortex-M3,
implemented in C and ARM assembly and tested using QEMU.

The project demonstrates firmware validation, UART-based
firmware installation, dual application slots, trial
boot confirmation, and automatic rollback without an
operating system or vendor firmware framework.

## Features

- Custom ARM assembly startup and interrupt vector table
- Independent bootloader and application linker scripts
- Memory-mapped UART communication
- Custom firmware image format with version information
- CRC32 integrity validation
- A/B firmware slots
- UART firmware transfer and installation
- Trial boot confirmation and automatic rollback
- Automated reset and corruption fault-injection tests

## Architecture

    CPU Reset
        |
    Bootloader
        |
    Firmware Validation
       / \
    Slot A  Slot B
       \ /
    Application Handoff

## Memory Map

| Region | Start Address | Size |
|---|---|---|
| Bootloader | 0x00000000 | 64 KB |
| Slot A | 0x00010000 | 512 KB |
| Slot B | 0x00090000 | 512 KB |
| Boot metadata | 0x00110000 | 4 bytes |
| Runtime RAM | 0x20000000 | 4 MB |

## Tools

- ARM GNU Toolchain
- QEMU (mps2-an385)
- GDB
- Python 3
- GNU Make

## Build and Run

```bash
make
make run
```

## Firmware Update Demonstration

```bash
python3 tools/send_update.py
```

Test a corrupted firmware transfer:

```bash
python3 tools/send_update.py --corrupt
```

## Automated Tests

```bash
make test
```

The test suite verifies:

- Normal firmware boot
- Fallback after firmware corruption
- Rejection of invalid firmware metadata
- Safe behavior when no valid firmware exists
- Successful firmware installation and confirmation
- Rejection of corrupted firmware transfers
- Automatic rollback after an unconfirmed boot
- Recovery from interrupted firmware transfers
- Rejection of oversized transfers

All nine automated tests pass, including additional
metadata and transfer interruption subtests.

## Project Structure

    bootloader/    Startup, validation and boot logic
    applications/ Application firmware
    common/        Shared boot metadata
    linker/        Custom linker scripts
    tools/         Packaging, upload and testing
    build/         Generated firmware artifacts

## Limitations

Firmware storage and boot metadata are modeled using
QEMU RAM. Recovery is tested across processor resets,
not physical flash power-loss events.

CRC32 detects corruption but does not authenticate
firmware. The implementation is a learning-oriented
prototype rather than a production secure bootloader.

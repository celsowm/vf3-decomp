#!/usr/bin/env python3
"""Make a live ARM7 replay fixture from a Flycast command checkpoint and its PCM."""

import argparse
from pathlib import Path
import struct
import wave

from aica_mixer_fixture import ARAM_OFFSET, ARAM_BYTES, REG_OFFSET, REG_BYTES, CHANNEL_OFFSET, CHANNEL_BYTES, CHANNEL_COUNT
from audio_state import inspect


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path)
    parser.add_argument("--frames", type=int, default=7500)
    args = parser.parse_args()
    if args.frames <= 0:
        parser.error("--frames must be positive")

    raw = (args.capture / "reference_aica_command.bin").read_bytes()
    offset, value, sample = struct.unpack_from("<IIQ", raw)
    if not 0x400 <= offset < 0x500 or offset % 4:
        parser.error("the command must address the AICA ring")
    block = raw[16:]
    inspect(block)
    ram = bytearray(block[ARAM_OFFSET:ARAM_OFFSET + ARAM_BYTES])
    struct.pack_into("<I", ram, offset, value)

    with wave.open(str(args.capture / "reference_aica.wav"), "rb") as audio:
        if (audio.getnchannels(), audio.getsampwidth(), audio.getframerate()) != (2, 2, 44100):
            parser.error("expected a 44.1 kHz stereo reference WAV")
        if sample + args.frames > audio.getnframes():
            parser.error("PCM capture ends inside the requested replay window")
        audio.setpos(sample)
        pcm = b"".join(struct.pack("<hh", right, left) for left, right in
                       struct.iter_unpack("<hh", audio.readframes(args.frames)))

    registers = block[REG_OFFSET:REG_OFFSET + REG_BYTES]
    channels = block[CHANNEL_OFFSET:CHANNEL_OFFSET + CHANNEL_COUNT * CHANNEL_BYTES]
    header = struct.pack("<8s6I", b"VF3MIX1\0", len(registers), len(ram), len(channels), 0, args.frames, 0)
    (args.capture / "command_mixer_fixture.bin").write_bytes(header + registers + ram + channels + pcm)

    pending, level, latched, latched_level, _ = struct.unpack_from("<BIBII", block, 8)
    arm = struct.unpack_from("<49I", block, 22)
    timers = struct.unpack_from("<6I", block, ARAM_OFFSET - 24)
    irq, fiq, mode, enabled, ticks = struct.unpack_from("<BBIBI", block, 218)
    seed = (*arm, *timers, level, latched_level, pending, latched, irq, fiq, mode, enabled, ticks)
    (args.capture / "command_arm_seed.bin").write_bytes(struct.pack("<64I", *seed))
    print(f"Command {value:08x} at {offset:04x}, starting at PCM frame {sample}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""Run a Flycast frame script in an isolated copy of its local build.

The runner copies the emulator and non-savestate device files into a new
directory under ``extract/analysis``. ``VF3_STATE`` and ``SAVEF`` therefore
operate only on that copy; retained states in ``tools/emu`` are never staged
or overwritten. The play script must end with one frame-clock ``EXITF``.

Example:
  python tools/flycast_capture.py --state tools/emu/flycast-build/data/vf3_26.state \
      --play tools/vf3_play_pose_capture.txt \
      --out extract/analysis/flycast_pose_capture_s26_v1
"""

from __future__ import annotations

import argparse
import mmap
import os
from pathlib import Path
import re
import shutil
import struct
import tempfile
import time
import subprocess
import sys
import wave

from boot_reads import REIOS_RE
from flycast_env import with_flycast_runtime
from ta_split import BLOCK, MARKER
from title_timing_compare import REFERENCE

ROOT = Path(__file__).resolve().parents[1]
ANALYSIS = ROOT / "extract" / "analysis"
DEFAULT_EMULATOR = ROOT / "tools" / "emu" / "flycast-build" / "flycast_v3.exe"
DEFAULT_ROM = ROOT / "rom" / "vf3.gdi"
EXITF_RE = re.compile(r"^\s*(\d+)\s+EXITF\s*(?:#.*)?$", re.IGNORECASE)
PVR_CAPTURE_BYTES = 8 + 32768 + 8 * 1024 * 1024


def repo_path(path: Path) -> Path:
    return path.resolve() if path.is_absolute() else (ROOT / path).resolve()


def validate_play(path: Path) -> int:
    exits: list[int] = []
    for line_number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        stripped = line.strip()
        if not stripped or stripped.startswith("#"):
            continue
        match = EXITF_RE.match(line)
        if match:
            exits.append(int(match.group(1)))
    if len(exits) != 1:
        raise ValueError("play script must contain exactly one frame-clock EXITF")
    return exits[0] + 1


def isolated_build(source_exe: Path, destination: Path) -> Path:
    destination.mkdir(parents=True)
    exe = destination / source_exe.name
    try:
        os.link(source_exe, exe)
    except OSError:
        shutil.copy2(source_exe, exe)

    source_root = source_exe.parent
    config = source_root / "emu.cfg"
    if config.is_file():
        shutil.copy2(config, destination / config.name)

    source_data = source_root / "data"
    target_data = destination / "data"
    target_data.mkdir()
    if source_data.is_dir():
        for source in source_data.rglob("*"):
            if not source.is_file() or ".state" in source.name.lower():
                continue
            relative = source.relative_to(source_data)
            target = target_data / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source, target)
    return exe


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--emulator", type=Path, default=DEFAULT_EMULATOR,
                        help=f"local Flycast executable (default: {DEFAULT_EMULATOR})")
    parser.add_argument("--rom", type=Path, default=DEFAULT_ROM,
                        help=f"disc image or GDI descriptor (default: {DEFAULT_ROM})")
    parser.add_argument("--state", type=Path,
                        help="optional source savestate; it is copied into the isolated data directory")
    parser.add_argument("--play", type=Path,
                        help="frame-clock input script containing exactly one EXITF")
    parser.add_argument("--arcade-pad", type=Path,
                        help="reference port-A input script with START END HEX_MASK per poll range")
    parser.add_argument("--arcade-poke", action="append", default=[], metavar="POLL:ADDR:BYTE",
                        help="from that controller poll on, keep one byte of game RAM at a value")
    parser.add_argument("--arcade-trace", action="store_true",
                        help="record actor state before each port-A poll in the reference build")
    parser.add_argument("--out", type=Path, required=True,
                        help="new isolated output directory under extract/analysis")
    parser.add_argument("--timeout", type=int, default=900,
                        help="maximum run time in seconds (default: 900)")
    parser.add_argument("--reference-frame", type=int,
                        help="capture TA and PVR state at this list-init index; omit --state for cold boot")
    parser.add_argument("--reference-metadata", action="store_true",
                        help="capture logs and requested checkpoints without storing the full TA stream; "
                             "supports cold-boot --play schedules with --hle-bios")
    parser.add_argument("--reference-dynarec", action="store_true",
                        help="use Flycast's dynamic recompiler to survey GD-ROM reads without TA markers")
    parser.add_argument("--pvr-checkpoint", type=int, action="append", default=[], metavar="INDEX",
                        help="also capture PVR state at this cold-boot list-init index; repeatable")
    parser.add_argument("--hle-bios", action="store_true",
                        help="cold boot through Flycast REIOS for comparison with the SDL host")
    parser.add_argument("--reference-rgb", action="store_true",
                        help="record actual OpenGL frames with a TEST_AUTOMATION reference build")
    parser.add_argument("--reference-pcm", action="store_true",
                        help="capture AICA samples through the selected TA marker with the PCM hook")
    parser.add_argument("--reference-keyon-aram", action="store_true",
                        help="dump the sound RAM on the first AICA key-on during PCM capture")
    parser.add_argument("--reference-aica-command", type=lambda value: int(value, 0), metavar="WORD",
                        help="capture AICA state when the SH-4 posts this command word")
    parser.add_argument("--reference-aica-command-offset", type=lambda value: int(value, 0), metavar="OFFSET",
                        help="limit --reference-aica-command capture to this ARAM offset")
    parser.add_argument("--reference-arm", action="store_true",
                        help="capture ARM7 bus events with the Flycast ARM observer")
    parser.add_argument("--reference-arm-read-pc", type=lambda value: int(value, 0), metavar="PC",
                        help="also retain nonzero ARM RAM reads at this instruction address")
    parser.add_argument("--reference-arm-window", nargs=2, type=int, metavar=("START", "END"),
                        help="limit ARM7 bus events to this half-open SH-4 cycle range")
    parser.add_argument("--reference-gd", action="store_true",
                        help="log REIOS DMA read requests and their SH-4 cycle timestamps")
    parser.add_argument("--reference-dma2-irq", action="store_true",
                        help="log channel 2 DMA signals and SH-4 interrupt entry while pending")
    parser.add_argument("--reference-title", action="store_true",
                        help="log the retail title state at each captured TA list initialization")
    parser.add_argument("--reference-ta-yuv-only", action="store_true",
                        help="keep only YUV sprite packets and TA markers in the reference stream")
    parser.add_argument("--reference-ta-sprites", action="store_true",
                        help="log the SH-4 PC and PR for sprite headers submitted to the TA")
    parser.add_argument("--reference-ta-word", type=lambda value: int(value, 0), metavar="WORD",
                        help="log the SH-4 PC and PR when a TA block starts with this word")
    parser.add_argument("--reference-state-pc", type=lambda value: int(value, 0),
                        action="append", default=[], metavar="PC",
                        help="dump Flycast registers and RAM on the first execution of PC; repeatable")
    parser.add_argument("--reference-state-pc-series", action="append", default=[],
                        metavar="PC:EVERY:SKIP[:NORAM]",
                        help="dump a repeated PC series; EVERY=1 records each hit, NORAM=1 keeps only registers")
    parser.add_argument("--reference-state-limit", type=int,
                        help="stop after this many completed states from a single PC series")
    parser.add_argument("--reference-aica-state-pc", type=lambda value: int(value, 0), metavar="PC",
                        help="dump Flycast's serialized AICA state when this SH-4 PC executes")
    parser.add_argument("--reference-state-ta", type=int, metavar="INDEX",
                        help="start matching state PCs after this TA list-init marker")
    parser.add_argument("--reference-title-poses", action="store_true",
                        help="record compact post-draw poses during a cold metadata capture")
    parser.add_argument("--reference-title-hair", action="store_true",
                        help="record opening head attachment matrices, cloth vertices and shadow volumes "
                             "during a cold metadata capture")
    parser.add_argument("--reference-draw-tas", metavar="TA[,TA...]",
                        help="log every model submission (selector, node, caller, XF) of these TA frames")
    parser.add_argument("--reference-write-range", nargs=2, type=lambda value: int(value, 0),
                        metavar=("ADDRESS", "BYTES"), help="log SH-4 writes that touch this main RAM range")
    parser.add_argument("--trace-instructions", action="store_true",
                        help="record every guest PC/opcode and print a histogram")
    parser.add_argument("--watch", type=Path,
                        help="record the PC and memory events configured in this watch file")
    parser.add_argument("--ram-pairs", type=int,
                        help="maximum number of entry/exit RAM pairs per watched PC")
    parser.add_argument("--trace-top", type=int, default=30,
                        help="number of histogram rows to keep (default: 30)")
    parser.add_argument("--trace-pc", type=lambda value: int(value, 0),
                        action="append", default=[], metavar="PC",
                        help="also report an exact PC count; repeatable")
    args = parser.parse_args(argv)

    emulator = repo_path(args.emulator)
    rom = repo_path(args.rom)
    play = repo_path(args.play) if args.play else None
    arcade_pad = repo_path(args.arcade_pad) if args.arcade_pad else None
    state = repo_path(args.state) if args.state else None
    watch = repo_path(args.watch) if args.watch else None
    out = repo_path(args.out)
    try:
        if not emulator.is_file():
            raise ValueError(f"emulator does not exist: {emulator}")
        if not rom.is_file():
            raise ValueError(f"disc image does not exist: {rom}")
        if play is not None and not play.is_file():
            raise ValueError(f"play script does not exist: {play}")
        if arcade_pad is not None and not arcade_pad.is_file():
            raise ValueError(f"Maple poll script does not exist: {arcade_pad}")
        if args.arcade_trace and (play or args.reference_dynarec):
            raise ValueError("--arcade-trace cannot be combined with --play or --reference-dynarec")
        if arcade_pad is not None and not args.arcade_trace:
            raise ValueError("--arcade-pad requires --arcade-trace for verification")
        if args.arcade_poke and not args.arcade_trace:
            raise ValueError("--arcade-poke requires --arcade-trace")
        if state is not None and not state.is_file():
            raise ValueError(f"savestate does not exist: {state}")
        if watch is not None and not watch.is_file():
            raise ValueError(f"watch file does not exist: {watch}")
        if args.ram_pairs is not None and (watch is None or args.ram_pairs < 1):
            raise ValueError("--ram-pairs requires --watch and a positive count")
        if args.timeout <= 0:
            raise ValueError("--timeout must be positive")
        if args.reference_dynarec and (not args.reference_metadata or args.reference_frame is not None):
            raise ValueError("--reference-dynarec requires --reference-metadata without --reference-frame")
        if args.reference_metadata and (state is not None or not args.hle_bios or watch or
                args.trace_instructions or args.ram_pairs or
                args.pvr_checkpoint or args.reference_rgb or
                args.reference_arm or args.reference_aica_command is not None or
                args.reference_aica_state_pc is not None or
                (args.reference_state_pc_series and args.reference_state_limit is None) or
                args.reference_ta_sprites or args.reference_ta_word is not None or args.reference_dma2_irq):
            raise ValueError("--reference-metadata requires --hle-bios without a loaded state or unbounded state series")
        if args.reference_metadata and not args.reference_dynarec and args.reference_frame is None:
            raise ValueError("--reference-metadata requires --reference-frame or --reference-dynarec")
        if args.reference_metadata and args.reference_draw_tas and args.reference_frame is None:
            raise ValueError("a metadata draw log requires --reference-frame")
        if args.hle_bios and state is not None:
            raise ValueError("--hle-bios requires a cold boot without --state")
        if (args.reference_rgb or args.reference_pcm) and args.reference_frame is None:
            raise ValueError("--reference-rgb and --reference-pcm require --reference-frame")
        if args.reference_keyon_aram and not args.reference_pcm:
            raise ValueError("--reference-keyon-aram requires --reference-pcm")
        if args.reference_aica_command is not None and (not args.reference_pcm or
                not 0 <= args.reference_aica_command <= 0xffffffff):
            raise ValueError("--reference-aica-command requires --reference-pcm and a 32-bit command word")
        if args.reference_aica_command_offset is not None and (
                args.reference_aica_command is None or
                not 0 <= args.reference_aica_command_offset < 0x200000 or
                args.reference_aica_command_offset & 3):
            raise ValueError("--reference-aica-command-offset requires a command and an aligned ARAM offset")
        if args.reference_arm and args.reference_frame is None:
            raise ValueError("--reference-arm requires --reference-frame")
        if args.reference_arm_read_pc is not None and (not args.reference_arm or
                not 0 <= args.reference_arm_read_pc <= 0xFFFFFFFF or args.reference_arm_read_pc & 3):
            raise ValueError("--reference-arm-read-pc requires --reference-arm and an aligned 32-bit PC")
        if args.reference_arm_window and (not args.reference_arm or
                not 0 <= args.reference_arm_window[0] < args.reference_arm_window[1]):
            raise ValueError("--reference-arm-window requires --reference-arm and increasing nonnegative cycles")
        if args.reference_gd and not args.hle_bios:
            raise ValueError("--reference-gd requires --hle-bios")
        if args.reference_title and args.reference_frame is None:
            raise ValueError("--reference-title requires --reference-frame")
        if args.reference_ta_yuv_only and args.reference_frame is None:
            raise ValueError("--reference-ta-yuv-only requires --reference-frame")
        if args.reference_ta_sprites and args.reference_frame is None:
            raise ValueError("--reference-ta-sprites requires --reference-frame")
        if args.reference_ta_word is not None and (args.reference_frame is None or
                not 0 <= args.reference_ta_word <= 0xFFFFFFFF):
            raise ValueError("--reference-ta-word requires --reference-frame and a 32-bit word")
        if args.reference_state_pc and (args.reference_frame is None or
                len(args.reference_state_pc) > 8 or
                any(pc & 1 or not 0 <= pc <= 0xFFFFFFFF for pc in args.reference_state_pc)):
            raise ValueError("--reference-state-pc requires --reference-frame and up to eight aligned 32-bit PCs")
        state_pc_specs = [f"{(pc + 2) & 0xFFFFFFFF:#x}" for pc in args.reference_state_pc]
        for spec in args.reference_state_pc_series:
            fields = spec.split(":")
            if len(fields) not in (3, 4):
                raise ValueError("state PC series must be PC:EVERY:SKIP[:NORAM]")
            pc, every, skip = (int(fields[i], 0) for i in range(3))
            noram = int(fields[3], 0) if len(fields) == 4 else 0
            if pc & 1 or not 0 <= pc <= 0xFFFFFFFF or every < 1 or skip < 0 or noram not in (0, 1):
                raise ValueError("invalid state PC series values")
            state_pc_specs.append(f"{(pc + 2) & 0xFFFFFFFF:#x}:{every}:{skip}:{noram}")
        if len(state_pc_specs) > 8:
            raise ValueError("state PC capture supports at most eight targets")
        if args.reference_state_pc_series and args.reference_frame is None:
            raise ValueError("--reference-state-pc-series requires --reference-frame")
        if args.reference_state_limit is not None and (len(state_pc_specs) != 1 or
                not args.reference_state_pc_series or args.reference_state_limit < 1):
            raise ValueError("--reference-state-limit needs one PC series and a positive count")
        if args.reference_state_ta is not None and (not state_pc_specs or
                not 0 <= args.reference_state_ta < args.reference_frame):
            raise ValueError("--reference-state-ta requires a state PC and a marker before --reference-frame")
        if args.reference_aica_state_pc is not None and (args.reference_frame is None or
                not 0 <= args.reference_aica_state_pc <= 0xFFFFFFFF or args.reference_aica_state_pc & 1):
            raise ValueError("--reference-aica-state-pc requires --reference-frame and an aligned 32-bit PC")
        if args.reference_title_poses and (not args.reference_metadata or args.reference_frame is None):
            raise ValueError("--reference-title-poses requires cold --reference-metadata with --reference-frame")
        if args.reference_title_hair and (not (args.reference_metadata or args.arcade_trace) or
                                         args.reference_frame is None or state):
            raise ValueError("--reference-title-hair requires a cold metadata or arcade capture with --reference-frame")
        if args.reference_write_range:
            address, length = args.reference_write_range
            if ((args.reference_frame is None and not args.arcade_trace) or
                    not 0 <= address <= 0xffffffff or length <= 0 or
                    not 0x0c000000 <= (address & 0x1fffffff) <= 0x0d000000 - length):
                raise ValueError("--reference-write-range requires a reference capture and a main RAM range")
        if args.pvr_checkpoint and (state is not None or args.reference_frame is None):
            raise ValueError("--pvr-checkpoint requires --reference-frame without --state")
        if not out.is_relative_to(ANALYSIS.resolve()) and not (
            args.reference_title_poses and out.is_relative_to(Path(tempfile.gettempdir()).resolve())
        ):
            raise ValueError("--out must be inside extract/analysis or, for title poses, the system temporary directory")
        if out.exists():
            raise ValueError(f"refusing to replace existing output directory: {out}")
        if args.reference_frame is not None:
            if args.reference_frame <= 0:
                raise ValueError("--reference-frame requires a positive frame number")
            if ((play and not args.reference_metadata) or watch or
                    args.trace_instructions or args.ram_pairs):
                raise ValueError("reference frames cannot be combined with watch or instruction traces")
            pvr_indices = sorted({args.reference_frame, *args.pvr_checkpoint})
            if len(pvr_indices) > 16 or pvr_indices[0] <= 0 or pvr_indices[-1] > 0xFFFFFFFF:
                raise ValueError("the reference recorder supports up to 16 positive 32-bit PVR indices")
            trace_frames = 0
        elif not args.reference_metadata and not args.arcade_trace:
            if not play:
                raise ValueError("the observer requires --play")
            trace_frames = validate_play(play)
        if args.trace_top <= 0:
            raise ValueError("--trace-top must be positive")
        if any(not 0 <= pc <= 0xFFFFFFFF for pc in args.trace_pc):
            raise ValueError("--trace-pc values must fit in 32 bits")
        if args.trace_pc and not args.trace_instructions:
            raise ValueError("--trace-pc requires --trace-instructions")
        if watch and args.trace_pc:
            raise ValueError("use flycast_trace_events.py to inspect mixed traces")
    except (OSError, ValueError) as exc:
        parser.error(str(exc))

    out.parent.mkdir(parents=True, exist_ok=True)
    try:
        isolated_exe = isolated_build(emulator, out)
    except OSError as exc:
        print(f"flycast_capture: cannot create isolated build: {exc}", file=sys.stderr)
        return 2

    env = {key: value for key, value in os.environ.items()
           if not key.upper().startswith("VF3_")}
    env = with_flycast_runtime(env)
    if args.reference_metadata:
        env["VF3_GDREAD_TRACE"] = "1"
        if not args.reference_dynarec:
            # The interpreter emits title markers only while TA capture is active.
            env["VF3_TA_DUMP"] = os.devnull
            env["VF3_TITLE_TRACE"] = "1"
    elif args.reference_frame is not None:
        # The reference executable uses Flycast's standard state autoload.
        if state is not None:
            shutil.copy2(state, out / "data/vf3.state")
        env["VF3_TA_DUMP"] = str(out / "reference_ta.bin")
        env["VF3_PVR_DUMP"] = str(out / "reference_pvr.bin")
        env["VF3_PVR_DUMP_FRAME"] = str(args.reference_frame)
        if state is None:
            # Cold boot has no state-load callback. Sample VRAM on the
            # TA_LIST_INIT marker before the selected block stream.
            env["VF3_PVR_DUMP_AT"] = str(out / "reference_pvr.bin")
            env["VF3_PVR_DUMP_AT_FRAMES"] = ",".join(map(str, pvr_indices))
    elif not args.arcade_trace:
        env["VF3_PLAY"] = str(play)
        if state is not None:
            env["VF3_STATE"] = str(state)
    if args.reference_title_hair:
        env["VF3_TITLE_HAIR"] = str(out / "reference_title_hair.bin")
        env["VF3_TITLE_CLOTH"] = str(out / "reference_title_cloth.bin")
        env["VF3_TITLE_SHADOW"] = str(out / "reference_title_shadow.bin")
        env["VF3_TITLE_POSES_END"] = str(args.reference_frame)
    if args.reference_draw_tas:
        env["VF3_DRAW_LOG"] = str(out / "reference_draws.txt")
        env["VF3_DRAW_TAS"] = args.reference_draw_tas
    if args.arcade_trace:
        if state is not None:
            shutil.copy2(state, out / "data/vf3.state")
        env["VF3_ARCADE_TRACE"] = str(out / "arcade_polls.csv")
        if arcade_pad is not None:
            env["VF3_ARCADE_PAD"] = str(arcade_pad)
        if args.arcade_poke:
            env["VF3_ARCADE_POKE"] = ",".join(args.arcade_poke)
    trace_path = out / "instruction_trace.bin"
    summary_path = out / "instruction_trace_summary.txt"
    pcm_path = out / "reference_aica.pcm"
    aram_path = out / "reference_keyon.aram"
    aica_command_path = out / "reference_aica_command.bin"
    arm_path = out / "reference_arm.bin"
    if args.reference_pcm:
        env["VF3_PCM_DUMP"] = str(pcm_path)
    if args.reference_keyon_aram:
        env["VF3_KEYON_ARAM"] = str(aram_path)
    if args.reference_aica_command is not None:
        env["VF3_AICA_COMMAND_WORD"] = hex(args.reference_aica_command)
        env["VF3_AICA_COMMAND_STATE"] = str(aica_command_path)
        if args.reference_aica_command_offset is not None:
            env["VF3_AICA_COMMAND_OFFSET"] = hex(args.reference_aica_command_offset)
    if args.reference_arm:
        env["VF3_ARM_TRACE"] = str(arm_path)
    if args.reference_arm_read_pc is not None:
        env["VF3_ARM_READ_PC"] = hex(args.reference_arm_read_pc)
    if args.reference_arm_window:
        env["VF3_ARM_WIN"] = ",".join(map(str, args.reference_arm_window))
    if args.reference_gd:
        env["VF3_GDREAD_TRACE"] = "1"
    if args.reference_dma2_irq:
        env["VF3_DMA2_TRACE"] = "1"
    if args.reference_title:
        env["VF3_TITLE_TRACE"] = "1"
    if args.reference_ta_yuv_only:
        env["VF3_TA_YUV_SPRITES_ONLY"] = "1"
    if args.reference_ta_sprites:
        env["VF3_TA_SPRITE_TRACE"] = "1"
    if args.reference_ta_word is not None:
        env["VF3_TA_TRACE_WORD"] = hex(args.reference_ta_word)
    if state_pc_specs:
        env["VF3_DUMP_STATE"] = str(out / "reference_state.bin")
        # The interpreter's hook receives the PC after fetching the opcode.
        env["VF3_DUMP_PC"] = ",".join(state_pc_specs)
    if args.reference_state_ta is not None:
        env["VF3_DUMP_TA_INDEX"] = str(args.reference_state_ta)
    if args.reference_aica_state_pc is not None:
        env["VF3_DUMP_AICA_STATE"] = str(out / "reference_aica_state.bin")
        env["VF3_DUMP_AICA_PC"] = hex((args.reference_aica_state_pc + 2) & 0xFFFFFFFF)
    if args.reference_title_poses:
        env["VF3_TITLE_POSES"] = str(out / "reference_title_poses.bin")
        env["VF3_TITLE_POSE_CONTEXT"] = str(out / "reference_title_pose_context.bin")
        env["VF3_TITLE_POSES_END"] = str(args.reference_frame)
    if args.reference_write_range:
        address, length = args.reference_write_range
        env["VF3_DUMP_WRITE_RANGE"] = f"{address:x},{length:x}"
    if args.trace_instructions or watch:
        env["VF3_INTERPRETER"] = "1"
        env["VF3_FULL"] = "1"
        env["VF3_TRACE"] = str(trace_path)
        env["VF3_INSTR"] = "1" if args.trace_instructions else "0"
        env["VF3_TRACE_FRAMES"] = str(trace_frames)
    if watch:
        env["VF3_WATCH"] = str(watch)
    if args.ram_pairs:
        env["VF3_RAMN"] = env["VF3_RAMNEXIT"] = str(args.ram_pairs)

    log_path = out / "run.log"
    command = [str(isolated_exe)]
    if args.hle_bios:
        command.extend(("-config", "config:UseReios=yes"))
    if args.reference_dynarec:
        command.extend(("-config", "config:Dynarec.Enabled=yes"))
    if args.arcade_trace:
        # The TA/state observer is initialized by the interpreter; the
        # controller hook works with either executor.
        command.extend(("-config", "config:Dynarec.Enabled=" +
                        ("no" if args.reference_frame is not None else "yes"),
                        "-config", "config:Dreamcast.AutoLoadState=" + ("yes" if state else "no"),
                        "-config", "log:LogToFile=no"))
    if (state_pc_specs or args.reference_write_range or args.reference_title_poses or
            args.reference_title_hair or args.reference_draw_tas or args.reference_ta_word is not None):
        command.extend(("-config", "config:Dynarec.Enabled=no"))
    rgb_path = out / "reference_rgb.bin"
    if args.reference_rgb:
        command.extend(("-config", "record:rawvid=reference_rgb.bin"))
    command.append(str(rom))
    timed_out = False
    state_limit_reached = False
    state_bytes = None
    if args.reference_state_limit is not None:
        no_ram = int(state_pc_specs[0].split(":")[-1])
        state_bytes = 55 * 8 if no_ram else 59 * 8 + 2 * 0x01000000
    try:
        with log_path.open("w", encoding="utf-8", errors="replace") as log:
            if args.reference_state_limit is None:
                result = subprocess.run(command, cwd=out, env=env, stdout=log,
                                        stderr=subprocess.STDOUT, timeout=args.timeout, check=False)
            else:
                deadline = time.monotonic() + args.timeout
                with subprocess.Popen(command, cwd=out, env=env, stdout=log, stderr=subprocess.STDOUT) as process:
                    try:
                        while process.poll() is None:
                            # Count only closed, complete files. Counting the next
                            # file as soon as it appears can kill Flycast halfway
                            # through its 32 MiB RAM snapshot.
                            complete_states = sum(
                                path.is_file() and path.stat().st_size == state_bytes
                                for path in out.glob('reference_state.bin.*')
                            )
                            if complete_states >= args.reference_state_limit:
                                state_limit_reached = True
                                break
                            if time.monotonic() >= deadline:
                                raise subprocess.TimeoutExpired(command, args.timeout)
                            time.sleep(0.1)
                    finally:
                        if process.poll() is None:
                            process.kill()
                        process.wait()
                result = subprocess.CompletedProcess(command, process.returncode)
    except subprocess.TimeoutExpired:
        timed_out = True
    except OSError as exc:
        print(f"flycast_capture: could not run Flycast: {exc}; log={log_path}",
              file=sys.stderr)
        return 2

    if args.arcade_trace:
        trace = out / "arcade_polls.csv"
        if not trace.is_file() or trace.stat().st_size < 120:
            print(f"flycast_capture: no port-A poll measurements; log={log_path}", file=sys.stderr)
            return 2
        print(f"reference Maple poll trace: {trace}")
        if args.reference_frame is None:
            return 0 if timed_out else result.returncode
    if state_limit_reached:
        print(f"reference state series: {args.reference_state_limit} completed states in {out}")
        return 0
    if args.reference_state_limit is not None:
        print(f"flycast_capture: state series did not reach {args.reference_state_limit}; log={log_path}",
              file=sys.stderr)
        return 2
    if args.reference_title_hair and (timed_out or result.returncode == 0):
        hair = out / "reference_title_hair.bin"
        if not hair.is_file() or not hair.stat().st_size or hair.stat().st_size % 80:
            print("flycast_capture: missing or incomplete head attachment matrices", file=sys.stderr)
            return 2
        cloth = out / "reference_title_cloth.bin"
        if not cloth.is_file() or not cloth.stat().st_size:
            print("flycast_capture: missing cloth vertices", file=sys.stderr)
            return 2
    if args.reference_metadata and (timed_out or result.returncode == 0):
        last_marker = -1
        has_gd = False
        with log_path.open(encoding="utf-8", errors="replace") as log:
            for line in log:
                if match := REFERENCE.search(line):
                    last_marker = max(last_marker, int(match[1]))
                elif not has_gd and REIOS_RE.search(line):
                    has_gd = True
        if args.reference_dynarec:
            print(f"reference GD-ROM survey: {log_path}")
        else:
            print(f"reference title and GD-ROM log through TA {last_marker}: {log_path}")
        if not has_gd or (args.reference_frame is not None and last_marker < args.reference_frame):
            print("flycast_capture: missing GD-ROM events or requested title marker", file=sys.stderr)
            return 2
        if args.reference_pcm and (not pcm_path.is_file() or pcm_path.stat().st_size == 0):
            print(f"flycast_capture: missing PCM capture: {pcm_path}", file=sys.stderr)
            return 2
        for pc in args.reference_state_pc:
            suffix = f".{(pc + 2) & 0xffffffff:08x}" if len(state_pc_specs) > 1 else ""
            checkpoint = out / f"reference_state.bin{suffix}"
            if not checkpoint.is_file() or checkpoint.stat().st_size == 0:
                print(f"flycast_capture: missing reference checkpoint at 0x{pc:08x}", file=sys.stderr)
                return 2
        if args.reference_draw_tas:
            draws = out / "reference_draws.txt"
            if not draws.is_file() or draws.stat().st_size == 0:
                print(f"flycast_capture: missing reference draw log; log={log_path}", file=sys.stderr)
                return 2
        return 0
    if args.reference_frame is not None and (timed_out or result.returncode == 0):
        ta = out / "reference_ta.bin"
        pvr_paths = ([out / "reference_pvr.bin"] if state is not None else
                     [out / f"reference_pvr.bin.{index}" for index in pvr_indices])
        if not (ta.is_file() and ta.stat().st_size > 32 and
                all(path.is_file() and path.stat().st_size == PVR_CAPTURE_BYTES for path in pvr_paths)):
            print(f"flycast_capture: incomplete TA or PVR capture; log={log_path}", file=sys.stderr)
            return 2
        marker = MARKER + struct.pack("<I", pvr_indices[-1])
        with ta.open("rb") as stream, mmap.mmap(stream.fileno(), 0, access=mmap.ACCESS_READ) as capture:
            pos = capture.find(marker)
            while pos >= 0 and pos % BLOCK:
                pos = capture.find(marker, pos + 1)
            if pos < 0 or pos + BLOCK > len(capture):
                print(f"flycast_capture: TA marker {pvr_indices[-1]} missing; log={log_path}",
                      file=sys.stderr)
                return 2
            pcm_frames, = struct.unpack_from("<Q", capture, pos + 16)
        if args.reference_rgb and (not rgb_path.is_file() or not rgb_path.stat().st_size):
            print("flycast_capture: no RGB frames; use a TEST_AUTOMATION OpenGL build",
                  file=sys.stderr)
            return 2
        if args.reference_keyon_aram:
            if not aram_path.is_file() or aram_path.stat().st_size != 0x200000:
                print(f"flycast_capture: incomplete AICA key-on RAM dump; log={log_path}", file=sys.stderr)
                return 2
            print(f"reference first key-on AICA RAM: {aram_path}")
        if args.reference_aica_command is not None:
            if not aica_command_path.is_file() or aica_command_path.stat().st_size <= 16:
                print(f"flycast_capture: missing AICA command state; log={log_path}", file=sys.stderr)
                return 2
            print(f"reference AICA command state: {aica_command_path}")
        if args.reference_arm:
            if not arm_path.is_file() or arm_path.stat().st_size < 48:
                print(f"flycast_capture: missing ARM bus trace; log={log_path}", file=sys.stderr)
                return 2
            print(f"reference ARM bus trace: {arm_path}")
        print(f"reference TA: {ta}")
        for path in pvr_paths:
            print(f"reference PVR: {path}")
        if args.reference_rgb:
            print(f"reference RGB: {rgb_path}")
        if args.reference_pcm:
            if not pcm_frames or not pcm_path.is_file() or pcm_path.stat().st_size < pcm_frames * 4:
                print(f"flycast_capture: incomplete AICA sample capture; log={log_path}", file=sys.stderr)
                return 2
            wav_path = out / "reference_aica.wav"
            with pcm_path.open("rb") as pcm, wave.open(str(wav_path), "wb") as wav:
                wav.setparams((2, 2, 44100, pcm_frames, "NONE", "not compressed"))
                remaining = pcm_frames * 4
                while remaining:
                    chunk = pcm.read(min(remaining, 65536))
                    if not chunk:
                        print(f"flycast_capture: truncated PCM at marker {pvr_indices[-1]}", file=sys.stderr)
                        return 2
                    wav.writeframesraw(chunk)
                    remaining -= len(chunk)
            print(f"reference AICA: {wav_path} ({pcm_frames} stereo frames)")
        return 0
    if timed_out:
        print(f"flycast_capture: timed out after {args.timeout}s; log={log_path}", file=sys.stderr)
        return 2

    saved_states = sorted((out / "data").glob("vf3_*.state"))
    print(f"return code: {result.returncode}")
    print(f"log: {log_path}")
    print(f"isolated data: {out / 'data'}")
    print("saved states:")
    for saved_state in saved_states:
        print(f"  {saved_state} ({saved_state.stat().st_size} bytes)")
    if not saved_states:
        print("  (none)")
    if watch:
        print(f"trace events: {trace_path}")
    elif args.trace_instructions:
        trace_tool = ROOT / "tools" / "trace_bin_sum.py"
        trace_command = [sys.executable, str(trace_tool), str(trace_path),
                         "--top", str(args.trace_top)]
        for pc in args.trace_pc:
            trace_command.extend(("--pc", hex(pc)))
        summary = subprocess.run(trace_command, cwd=ROOT, check=False,
                                 capture_output=True, text=True)
        summary_path.write_text(summary.stdout + summary.stderr,
                                encoding="utf-8")
        print(f"instruction trace: {trace_path}")
        print(f"trace summary: {summary_path}")
        if summary.returncode:
            print(f"trace_bin_sum.py exited {summary.returncode}",
                  file=sys.stderr)
            return summary.returncode
    return result.returncode


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""Archive large capture files as standard Zstandard streams and verify the original bytes."""

import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys


GIB = 1024**3
BLOCK = 8 * 1024**2


def archive(source, zstd, threads, reserve):
    source = source.resolve(strict=True)
    target = source.with_name(source.name + ".zst")
    manifest = target.with_suffix(".zst.json")
    partial = target.with_suffix(".zst.part")
    if any(path.exists() for path in (target, manifest, partial)):
        raise FileExistsError(f"archive or partial file already exists for {source}")
    if shutil.disk_usage(source.parent).free <= reserve:
        raise OSError(f"free space is below the {reserve / GIB:g} GiB reserve")

    initial = source.stat()
    print(f"Archiving {source} ({initial.st_size / GIB:.2f} GiB)", flush=True)
    with source.open("rb") as original:
        original_hash = hashlib.file_digest(original, "sha256").hexdigest()

    output = partial.open("xb")
    try:
        with output, subprocess.Popen(
            [zstd, "-q", "-3", f"-T{threads}", "--long=24", "-c", str(source)],
            stdout=subprocess.PIPE,
        ) as encoder:
            try:
                while block := encoder.stdout.read(BLOCK):
                    if shutil.disk_usage(source.parent).free < reserve + len(block):
                        raise OSError(f"free space fell below the {reserve / GIB:g} GiB reserve")
                    output.write(block)
                if encoder.wait():
                    raise OSError("Zstandard compression failed")
            finally:
                if encoder.poll() is None:
                    encoder.kill()

        compressed = partial.stat().st_size
        if compressed >= initial.st_size:
            raise OSError("compressed file would take at least as much space as the source")

        print(f"Verifying {compressed / GIB:.2f} GiB archive for {source.name}", flush=True)
        restored_size = 0
        restored_hash = hashlib.sha256()
        with subprocess.Popen([zstd, "-qdc", str(partial)], stdout=subprocess.PIPE) as decoder:
            while block := decoder.stdout.read(BLOCK):
                restored_hash.update(block)
                restored_size += len(block)
            if decoder.wait():
                raise OSError("Zstandard decompression failed")
        current = source.stat()
        if (restored_size != initial.st_size or restored_hash.hexdigest() != original_hash or
                (current.st_size, current.st_mtime_ns) != (initial.st_size, initial.st_mtime_ns)):
            raise OSError("restored bytes differ or the source changed during archival")

        partial.rename(target)
        with manifest.open("x", encoding="utf-8") as record:
            json.dump(dict(source=source.name, bytes=restored_size, sha256=original_hash,
                           compressed_bytes=compressed), record, indent=2)
            record.write("\n")
    finally:
        partial.unlink(missing_ok=True)
    print(f"Verified {target} ({(restored_size - compressed) / GIB:.2f} GiB smaller)", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, nargs="+")
    parser.add_argument("--zstd", default="zstd", help="path to the Zstandard CLI")
    parser.add_argument("--threads", type=int, default=4)
    parser.add_argument("--reserve-gib", type=int, default=8)
    args = parser.parse_args()
    if args.threads < 1 or args.reserve_gib < 1:
        parser.error("thread count and free-space reserve must be positive")
    try:
        for source in args.source:
            archive(source, args.zstd, args.threads, args.reserve_gib * GIB)
    except OSError as error:
        print(f"archive_capture: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

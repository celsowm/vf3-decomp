#!/usr/bin/env python3
"""Machine-readable native ledger for the readable registry.

This is the M0 baseline tool of docs/re/native_completion_plan.md.  It keeps
five evidence fields independent; none of them implies the next one:

  mapped             a C definition for the entry's native symbol exists in a
                     native library listed in CMakeLists.txt
  differential_tested a test source calls that symbol and the readable entry
  mutation_tested    a mutation file changes observable lines of the definition
  capture_tested     the test uses an original .cases corpus (oracle leg)
  integrated         a runtime source calls the symbol (not just a test)

A count of mapped definitions is NOT a count of verified runtime behaviour.
Aliases are only accepted with a written rationale below; they name a *whole*
registered entry, not a narrower shared arithmetic helper.
"""
from __future__ import annotations

import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT_JSON = ROOT / "docs" / "native_ledger.json"
OUT_CSV = ROOT / "docs" / "native_ledger.csv"

# Reviewed aliases.  Each must name a native function whose complete contract
# is the registered entry, with a differential test that crosses the mapping.
ALIASES = {
    "rotate_x": ("vf3_native_matrix_rotate_x",
                 "Registry rotate_x (0x0c03c6c0) builds the XMTRX rotate-X columns; "
                 "src/native/matrix_rotate_x.c + tests/matrix_rotate_x_native_replay.c "
                 "cross it against vf3_rotate_x_entry."),
    "rotate_y": ("vf3_native_matrix_rotate_y",
                 "Registry rotate_y (0x0c03c880) builds the XMTRX rotate-Y columns; "
                 "src/native/matrix_rotate_y.c + tests/matrix_rotate_y_native_replay.c."),
    "rotate_z": ("vf3_native_matrix_rotate_z",
                 "Registry rotate_z (0x0c03c940) builds the XMTRX rotate-Z columns; "
                 "src/native/matrix_rotate_z.c + tests/matrix_rotate_z_native_replay.c."),
    "float_scale_b": ("vf3_native_float_scale",
                      "Registry float_scale_b (0x0c093a24) is the second published "
                      "entry of the one float-scale body in src/native/float_scale.c."),
    "div_signed": ("vf3_native_mod_s32",
                   "0x0c042d7c is registered twice: div_signed and mod_s32 are two "
                   "names of the same signed remainder entry (src/fight/math_readable.c); "
                   "the dispatcher serves the first row. See docs/re/native_div_helpers.md."),
    "matrix_identity": ("vf3_native_xmtrx_identity",
                        "Registry matrix_identity (0x0c03ccb0) is XMTRX identity; "
                        "src/native/xmtrx_identity.c + its native replay test."),
    "root_orientation": ("vf3_native_root_orientation_entry",
                         "Registry root_orientation (0x0c09d9ea) is the entry wrapper; "
                         "the plain vf3_native_root_orientation is its shared helper. "
                         "See docs/re/native_matrix_wrappers.md."),
}

# Grouped mutation lists: several entries are proved by one list.  The strict
# source-line match below still decides whether a group actually targets the
# definition, so a group name alone cannot create false evidence.
MUTATION_GROUPS = {
    "matrix_io": ["matrix_store", "matrix_load", "matrix_transpose"],
    "matrix_frame": ["matrix_frame_a", "matrix_frame_b", "matrix_frame_c"],
    "matrix_wrappers": ["store_keep_translation", "xform_axis", "rotate_euler",
                        "vec3_load", "call_seq_da1e", "root_orientation"],
    "matrix_concat": ["matrix_concat_parent"],
    "matrix_op_dispatch": ["matrix_op_dispatch_38"],
    "gd_service_stub": ["gd_get_cmd_stat_stub", "gd_exec_server_stub"],
    "table_getter": ["table_getter_1", "table_getter_0"],
    "sin_cos": ["sin_u16", "cos_u16"],
    "vertex_writer": ["vertex_writer0", "vertex_writer1"],
    "div_helpers": ["div_signed", "div_s32", "div_u32", "mod_u32", "mod_s32"],
    "queue_ops": ["queue_reset", "queue_push", "queue_pop"],
    "native_motion_aim": ["aim_step"],
    # aim_frame/aim_frame_b are split across aim_math.c and motion_aim.c;
    # each source gets its own mutation gate.
    "aim_math_motion": ["aim_frame", "aim_frame_b"],
    "pose_callees_halfword_frame": ["halfword_frame"],
    "pose_callees_matrix_basis": ["matrix_basis"],
    "pose_callees_facing_update": ["facing_update"],
    "pose_callees_aim_midpoints": ["aim_midpoints"],
    "pose_blend": ["pose_blend"],
    "vec_offset": ["vec_offset3"],
    "render_callback": ["render_callback_stub"],
    "xmtrx_transpose": ["matrix_transpose"],
    "pose_blend_full": ["pose_blend"],
    "native_motion_aimframe": ["aim_frame", "aim_frame_b"],
}

KNOWN_LIMITATIONS = {
    "vtable_trampoline": (
        "Untrusted: the readable port does not match the retained translation "
        "(wrong r14 restore and literal-pool/global address), marked unexercised "
        "in the ledger; no native port may be credited before that is resolved."),
}

RUNTIME_GLOBS = ("src/native/*.c", "src/fight/native_tick.c", "src/host/*.c",
                 "src/sys/native_assets.c", "src/main.c")


def text(path: Path) -> str:
    return path.read_text(encoding="utf-8", errors="replace")


def strip_comments(src: str) -> str:
    return re.sub(r"/\*.*?\*/|//[^\n]*", "", src, flags=re.S)


def cmake_sources(block_name: str) -> list[str]:
    cmake = text(ROOT / "CMakeLists.txt")
    m = re.search(r"add_library\(\s*" + block_name + r"\s+STATIC\s+(.*?)\)", cmake, re.S)
    if not m:
        return []
    return re.findall(r"src/native/[\w./-]+\.c", m.group(1))


def plan_rows() -> dict[str, dict]:
    """Parse the unmatched-entry work table of docs/re/native_completion_plan.md."""
    body = text(ROOT / "docs/re/native_completion_plan.md")
    out = {}
    group = ""
    for line in body.splitlines():
        head = re.match(r"### ([A-E])\.\s+(.*)", line)
        if head:
            group = head.group(1)
        row = re.match(r"\|\s*`([^`]+)`\s*\|\s*`(0x[0-9a-f]+)`\s*\|\s*(.*?)\s*\|", line)
        if row and group:
            out[row.group(2)] = {"group": group, "name": row.group(1),
                                 "work": row.group(3)}
    return out


def cmake_test_targets() -> dict[str, str]:
    cmake = text(ROOT / "CMakeLists.txt")
    return {m.group(2): m.group(1) for m in re.finditer(
        r"add_executable\((\w+)\s+tests/([\w/.-]+\.c)", cmake)}


def mutation_result(notes: list[str]) -> dict | None:
    """Reported gate result in an RE note; a number here is a claim to re-run."""
    pats = [r"(\d+)\s*/\s*(\d+)[^\n]{0,40}?mutations?",
            r"mutations?[^\n]{0,80}?(\d+)\s*/\s*(\d+)",
            r"(\d+)\s+mutations?[^\n]{0,40}?(\d+)\s*/\s*(\d+)"]
    for note in notes:
        body = text(ROOT / note)
        for pat in pats:
            m = re.search(pat, body, re.I)
            if m:
                a, b = int(m.group(1)), int(m.group(2))
                if b and a <= b:
                    return {"note": note, "caught": a, "total": b}
    return None


def native_definitions() -> dict[str, list[str]]:
    defs: dict[str, list[str]] = {}
    files = sorted(set(cmake_sources("vf3nativeview") + cmake_sources("vf3nativegame")))
    for name in files:
        src = strip_comments(text(ROOT / name))
        for m in re.finditer(
            r"\b(vf3_native_[A-Za-z0-9_]+)\s*\([^;{}]*?\)\s*\{", src, re.S):
            defs.setdefault(m.group(1), []).append(name)
    return defs, files


def registry_entries() -> tuple[list[dict], list[str]]:
    src = strip_comments(text(ROOT / "src/fight/readable.c"))
    rows = []
    for m in re.finditer(
        r"\{\s*(0x0c[0-9a-fA-F]{6})u\s*,\s*\"([^\"]+)\"\s*,\s*(vf3_[A-Za-z0-9_]+)",
        src,
    ):
        addr = m.group(1).lower()
        rows.append({"address": addr, "name": m.group(2),
                     "readable_symbol": m.group(3)})
    by_addr: dict[str, list[str]] = {}
    for row in rows:
        by_addr.setdefault(row["address"], []).append(row["name"])
    duplicates = [f"{a}: {', '.join(v)}" for a, v in by_addr.items() if len(v) > 1]
    return rows, duplicates


def find_evidence(symbol: str, name: str, entry_fn: str, address: str,
                  source_files: list[str]):
    tests, mutations, oracle = [], [], []
    short = symbol.removeprefix("vf3_native_")
    stems = {name, short}
    for group, members in MUTATION_GROUPS.items():
        if name in members:
            stems.add(group)
    for path in sorted((ROOT / "tests").glob("*")):
        if path.suffix not in (".c", ".h") or not path.is_file():
            continue
        body = text(path)
        if symbol in body:
            tests.append(path.name)
        # An oracle test usually routes the *readable* port, not the native
        # symbol; recognise it by the registered entry function or address.
        if "oracle" in path.name.lower() and (
            entry_fn in body or address.replace("0x0c", "0x8c") in body.lower()
            or address in body.lower()
        ):
            corpora = sorted(set(re.findall(r"[\w/\\.-]+\.cases", body)))
            oracle.append({"file": path.name, "corpora": corpora})
    # Full-RAM captures are supplied to this test on its command line, rather
    # than appearing as .cases literals in its source. Record the evidence only
    # while the captured file and the dedicated replay are both present.
    real_clip = ROOT / "extract/analysis/golden_clip_real_boundary_vf3_7.bin"
    if (name == "poly_clip_walk" and real_clip.is_file() and real_clip.stat().st_size
            and (ROOT / "tests/poly_clip_real_replay.c").is_file()):
        oracle.append({"file": "poly_clip_real_replay.c", "corpora": [real_clip.relative_to(ROOT).as_posix()]})
    real_display = ROOT / "extract/analysis/golden_display_real_vf3_7.bin"
    if (name == "display_list" and real_display.is_file() and real_display.stat().st_size
            and (ROOT / "tests/display_real_replay.c").is_file()):
        oracle.append({"file": "display_real_replay.c", "corpora": [real_display.relative_to(ROOT).as_posix()]})
    # A mutation file belongs to this definition only when its file stem names
    # the entry AND its 'old' strings occur in the native source.  Counting an
    # incidental shared line from an unrelated mutation file is not evidence.
    # Grouped gates mutate the entry's own source plus its helpers, so look
    # across the native tree for those, never for an ungrouped file.
    sources = "\n".join(text(ROOT / f) for f in source_files)
    if any(s in stems for s in MUTATION_GROUPS):
        sources += "\n" + "\n".join(
            text(p) for p in sorted((ROOT / "src/native").glob("*.c")))
    for path in sorted((ROOT / "tests").glob("*mutations*.json")):
        stem = path.name[: -len("_mutations.json")]
        if stem not in stems and stem not in {s + "_native" for s in stems}:
            continue
        try:
            entries = json.loads(text(path))
        except (ValueError, UnicodeDecodeError):
            continue
        if not isinstance(entries, list):
            continue
        matched = 0
        total = 0
        for e in entries:
            for sub in e.get("subs", []):
                if isinstance(sub, (list, tuple)) and sub:
                    total += 1
                    if str(sub[0]) in sources:
                        matched += 1
        if matched and matched * 2 >= total:
            mutations.append({"file": path.name, "matched": matched, "total": total})
    return tests, mutations, oracle


def find_integrations(symbol: str, definition_files: list[str]) -> list[str]:
    sites = []
    patterns = [ROOT / p for p in RUNTIME_GLOBS]
    files: list[Path] = []
    for pat in patterns:
        files.extend(pat.parent.glob(pat.name) if "*" in pat.name else [pat])
    for path in sorted(set(files)):
        rel = path.relative_to(ROOT).as_posix()
        if rel in definition_files:
            continue
        src = strip_comments(text(path))
        n = len(re.findall(r"\b" + re.escape(symbol) + r"\s*\(", src))
        if n:
            sites.append({"file": rel, "calls": n})
    return sites


def find_notes(address: str, name: str, symbol: str) -> list[str]:
    needles = [address.lower().replace("0x0c", "0x8c"), address.lower(),
               name.lower(), symbol.replace("vf3_native_", "")]
    notes = []
    for path in sorted((ROOT / "docs/re").glob("*.md")):
        low = text(path).lower()
        if any(n in low for n in needles):
            notes.append(path.relative_to(ROOT).as_posix())
    return notes


def main() -> None:
    # Verification results are written by the audit tools, not derived from
    # the source tree.  Preserve them across ledger regeneration.
    prior = {}
    if OUT_JSON.exists():
        try:
            old = json.loads(OUT_JSON.read_text(encoding="utf-8"))
            prior = {(r["address"], r["name"]): r for r in old.get("rows", [])}
        except (ValueError, KeyError, TypeError):
            prior = {}
    defs, build_sources = native_definitions()
    targets = cmake_test_targets()
    plan = plan_rows()
    rows, duplicates = registry_entries()
    ledger = []
    for row in rows:
        name = row["name"]
        alias, rationale = ALIASES.get(name, (None, ""))
        symbol = alias or "vf3_native_" + name
        source_files = defs.get(symbol, [])
        tests, mutations, captures = find_evidence(
            symbol, name, row["readable_symbol"], row["address"], source_files)
        integrations = find_integrations(symbol, source_files)
        notes = find_notes(row["address"], name, symbol)
        short_name = symbol.removeprefix("vf3_native_")
        preferred = [t for t in tests if t in targets and "native" in t
                     and t.replace("_native_replay.c", "") in {name, short_name}]
        differential_target = next(
            (targets[t] for t in preferred),
            next((targets[t] for t in tests if t in targets and "native" in t), None))
        limitations = []
        if name in KNOWN_LIMITATIONS:
            limitations.append(KNOWN_LIMITATIONS[name])
        if name in {d.split(": ")[1].split(", ")[0] for d in duplicates} or any(
            name in d for d in duplicates
        ):
            limitations.append("Duplicate registry address; dispatcher serves the first row.")
        if not source_files:
            limitations.append(f"No native definition for {symbol} in vf3nativeview/vf3nativegame.")
        if source_files and not tests:
            limitations.append("No differential test calls the native symbol.")
        if source_files and tests and not mutations:
            limitations.append("No mutation file targets the native definition.")
        if not any(c["corpora"] for c in captures):
            limitations.append("No captured oracle leg for this entry.")
        if not integrations:
            limitations.append("No runtime call site; integration unverified.")
        if symbol == "vf3_native_display_list":
            limitations.append("Fight-tick call site is opt-in via VF3_NATIVE_DISPLAY_LIST; full-fight integration remains unverified.")
        work = plan.get(row["address"])
        before = prior.get((row["address"], row["name"]), {})
        row_out = {
            **row,
            "plan_group": work["group"] if work else None,
            "plan_work": work["work"] if work else None,
            "native_symbol": symbol,
            "alias_rationale": rationale,
            "definition_files": source_files,
            "evidence": {
                "mapped": bool(source_files),
                "differential_tested": bool(source_files and tests),
                "mutation_tested": bool(source_files and mutations),
                "capture_tested": bool(source_files and captures),
                "runtime_call_site": bool(integrations),
                "contract_reviewed": bool(source_files and tests and mutations and
                                          find_notes(row["address"], name, symbol)),
            },
            "tests": tests,
            "differential_target": differential_target,
            "mutation_files": mutations,
            "mutation_result_reported": mutation_result(notes) if mutations else None,
            "oracle_tests": captures,
            "runtime_call_sites": integrations,
            "notes": notes,
            "limitations": limitations,
        }
        for key in ("mutation_result_reported", "mutation_result_verified",
                    "differential_result"):
            if key in before:
                row_out[key] = before[key]
        ledger.append(row_out)

    OUT_JSON.write_text(json.dumps({
        "baseline": "2026-11-23 / 8519b15",
        "plan": "docs/re/native_completion_plan.md",
        "note": "Mapped is a definition count, not verified runtime behaviour.",
        "registry_rows": len(ledger),
        "unique_addresses": len({r["address"] for r in ledger}),
        "duplicate_addresses": duplicates,
        "build_native_sources": build_sources,
        "plan_unmatched_rows": len(plan),
        "rows": ledger,
    }, indent=2) + "\n", encoding="utf-8")
    with OUT_CSV.open("w", encoding="utf-8", newline="") as f:
        import csv
        w = csv.writer(f)
        w.writerow(["address", "name", "native_symbol", "mapped", "differential",
                    "mutation", "capture", "runtime_call", "contract_reviewed",
                    "tests", "mutation_files", "limitations"])
        for r in ledger:
            e = r["evidence"]
            w.writerow([r["address"], r["name"], r["native_symbol"],
                        int(e["mapped"]), int(e["differential_tested"]),
                        int(e["mutation_tested"]), int(e["capture_tested"]),
                        int(e["runtime_call_site"]), int(e["contract_reviewed"]),
                        " ".join(r["tests"]),
                        " ".join(m["file"] for m in r["mutation_files"]),
                        " | ".join(r["limitations"])])

    flags = ["mapped", "differential_tested", "mutation_tested",
             "capture_tested", "runtime_call_site", "contract_reviewed"]
    print(f"registry rows: {len(ledger)}; unique addresses: "
          f"{len({r['address'] for r in ledger})}; duplicates: {len(duplicates)}")
    for flag in flags:
        n = sum(1 for r in ledger if r["evidence"][flag])
        print(f"  {flag}: {n}/{len(ledger)} ({n*100/len(ledger):.1f}%)")
    print("Unmapped entries:")
    for r in ledger:
        if not r["evidence"]["mapped"]:
            print(f"  {r['address']} {r['name']}")
    print(f"Wrote {OUT_JSON.relative_to(ROOT)} and {OUT_CSV.relative_to(ROOT)}")


if __name__ == "__main__":
    main()

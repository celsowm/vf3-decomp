#!/usr/bin/env python3
"""Print the tail of a Codex session log (rollout-*.jsonl) to hand work over.

Messages only by default; --calls adds tool calls and their truncated output.

    python tools/codex_session.py ~/.codex/sessions/.../rollout-X.jsonl --last 30
"""

import argparse
import json
from pathlib import Path
import sys


def entries(path, calls):
    with path.open(encoding="utf-8") as stream:
        for line in stream:
            item = json.loads(line)
            if item.get("type") != "response_item":
                continue
            payload, when = item.get("payload", {}), item.get("timestamp", "")
            kind = payload.get("type")
            if kind == "message" and payload.get("role") in ("user", "assistant"):
                text = " ".join(part.get("text", "") for part in payload.get("content", []))
                if not text.startswith("<"):
                    yield when, payload["role"], text
            elif calls and kind in ("function_call", "custom_tool_call"):
                yield when, "call", payload.get("arguments") or payload.get("input") or ""
            elif calls and kind in ("function_call_output", "custom_tool_call_output"):
                output = payload.get("output")
                yield when, "output", output if isinstance(output, str) else json.dumps(output)


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("log", type=Path)
    parser.add_argument("--last", type=int, default=30)
    parser.add_argument("--calls", action="store_true")
    parser.add_argument("--width", type=int, default=900, help="characters per entry")
    args = parser.parse_args()
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    for when, role, text in list(entries(args.log, args.calls))[-args.last:]:
        print(f"{when} {role}: {text[:args.width]}\n")


if __name__ == "__main__":
    main()

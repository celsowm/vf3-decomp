#!/usr/bin/env python3
"""Save the VF3tb command lists of virtuafighter.com, read through Safari.

The disc holds every command but no move names, so the names come from that
community list.  The site turns scripted downloads away; this tool opens each
page in the user's own Safari, one at a time with a pause, and reads what the
page shows.  It stops if anything but a command list appears (a verification
page, for example): solve it in Safari and run the tool again.

macOS only.  Safari needs Develop > Allow JavaScript from Apple Events.

    python tools/fetch_move_names.py                  # fighters not saved yet
    python tools/fetch_move_names.py Akira --refresh

Output: extract/analysis/move_names/<fighter>.json (local, never committed).
Compare it with the disc with tools/move_names_check.py.
"""
import argparse
import json
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "extract" / "analysis" / "move_names"
SITE = "virtuafighter.com/commands/list"
URL = "https://" + SITE + "?ver=3tb&chara="
# our name: the site's name.  The site has no VF3tb list for Dural.
FIGHTERS = {"Akira": "akira", "Jacky": "jacky", "Sarah": "sarah",
            "Kage": "kage", "Lau": "lau", "Jeffry": "jeffry", "Pai": "pai",
            "Wolf": "wolf", "Shun": "shun", "Lion": "lion", "Aoi": "aoi",
            "Taka-Arashi": "taka"}

# argv: the part of the URL that marks our tab, then a URL to open or "", then
# the JavaScript to run or "".
SAFARI = """
on run argv
  tell application "Safari"
    repeat with w in windows
      repeat with t in tabs of w
        set here to ""
        try
          set here to URL of t
        end try
        if here contains (item 1 of argv) then
          if (item 2 of argv) is not "" then
            set URL of t to item 2 of argv
            return "opened"
          end if
          return (do JavaScript (item 3 of argv) in t)
        end if
      end repeat
    end repeat
    if (item 2 of argv) is not "" then
      make new document with properties {URL:item 2 of argv}
      return "opened"
    end if
  end tell
  return ""
end run
"""

# The command is a row of icons; each icon's alt text is its notation ("[P]").
READ = """
(function () {
  var text = function (node) {
    var out = "";
    (function walk(n) {
      if (!n) return;
      if (n.nodeType === 3) out += n.nodeValue;
      else if (n.tagName === "IMG") out += n.alt;
      else n.childNodes.forEach(walk);
    })(node);
    return out.replace(/\\s+/g, " ").trim();
  };
  var fields = ["damage", "level", "exe", "active", "total", "guard",
                "normal_hit", "counter_hit", "escape", "sober", "notes"];
  return JSON.stringify({
    url: location.href, title: document.title, ready: document.readyState,
    moves: [].map.call(document.querySelectorAll("li.commandlistItem"),
      function (li) {
        var row = {id: li.id.replace("cmdId_", ""),
                   name: text(li.querySelector(".name")),
                   command: text(li.querySelector(".command"))};
        fields.forEach(function (f) {
          row[f] = text(li.querySelector(".commandlistBlock." + f));
        });
        return row;
      })
  });
})()
"""


def safari(url="", script=""):
    done = subprocess.run(["osascript", "-", SITE, url, script], input=SAFARI,
                          capture_output=True, text=True)
    if done.returncode:
        sys.exit("Safari: " + done.stderr.strip())
    return done.stdout.strip()


def page(chara, timeout):
    """The command list once Safari shows it, or None."""
    safari(url=URL + chara)
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        time.sleep(2)
        answer = safari(script=READ)
        if not answer:
            continue
        found = json.loads(answer)
        if ("chara=" + chara in found["url"] and found["ready"] == "complete"
                and "Command List" in found["title"] and found["moves"]):
            return found
    return None


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("fighter", nargs="*", help="names; all by default")
    ap.add_argument("--refresh", action="store_true",
                    help="read again what is already saved")
    ap.add_argument("--pause", type=float, default=10.0,
                    help="seconds between pages (default 10)")
    ap.add_argument("--timeout", type=float, default=40.0)
    ap.add_argument("--out", type=Path, default=OUT)
    args = ap.parse_args()
    if sys.platform != "darwin":
        ap.error("needs Safari on macOS")
    known = {name.lower(): name for name in FIGHTERS}
    for name in args.fighter:
        if name.lower() not in known:
            ap.error("unknown fighter %s; use %s" % (name, ", ".join(FIGHTERS)))
    wanted = [known[n.lower()] for n in args.fighter] or list(FIGHTERS)
    args.out.mkdir(parents=True, exist_ok=True)
    first = True
    for name in wanted:
        path = args.out / (name.lower() + ".json")
        if path.exists() and not args.refresh:
            print("%-12s already saved" % name)
            continue
        if not first:
            time.sleep(args.pause)
        first = False
        found = page(FIGHTERS[name], args.timeout)
        if found is None:
            sys.exit("%s: Safari is not showing a command list; look at the "
                     "tab, then run this again" % name)
        del found["ready"]
        found["fighter"] = name
        path.write_text(json.dumps(found, ensure_ascii=False, indent=1) + "\n",
                        encoding="utf-8")
        print("%-12s %d entries" % (name, len(found["moves"])))
    return 0


if __name__ == "__main__":
    sys.exit(main())

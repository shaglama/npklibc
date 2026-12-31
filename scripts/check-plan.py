#!/usr/bin/env python3
"""Reject dangling prerequisites, cycles, orphan packages and premature completion."""
from pathlib import Path
import re
import sys


def check(path):
    states = {}
    deps = {}
    stage = None
    for line, text in enumerate(path.read_text().splitlines(), 1):
        if text.startswith("## "):
            stage = text[3]
        if not text.startswith("|") or text.startswith(("| ID |", "| --- ")):
            continue
        fields = [s.strip() for s in text.split("|")[1:-1]]
        where = f"{path}:{line}"
        if len(fields) != 5 or not all(fields):
            sys.exit(f"{where} expected five nonempty fields")
        key, needs, state, change, test = fields
        if not re.fullmatch("[0-8][0-9]{2}", key) or key in states or key[0] != stage:
            sys.exit(f"{where} duplicate or misplaced ID {key}")
        if state not in {"open", "active", "blocked", "done"}:
            sys.exit(f"{where} unknown state {state}")
        deps[key] = [] if needs == "-" else needs.split()
        for dep in deps[key]:
            if dep not in states:
                sys.exit(f"{where} {key} needs missing or later package {dep}")
            if state in {"done", "active"} and states[dep] != "done":
                sys.exit(f"{where} {key} needs unfinished {dep}")
        states[key] = state

    def ancestors(key):
        if key in seen:
            return
        seen.add(key)
        for dep in deps[key]:
            ancestors(dep)

    seen = set()
    if "807" not in states or "001" not in states:
        sys.exit("Missing first or last package")
    ancestors("807")
    if seen != states.keys():
        sys.exit(f"Unconnected packages: {sorted(states.keys() - seen)}")
    ready = [k for k, v in states.items() if v in {"open", "active"}
             and all(states[d] == "done" for d in deps[k])]
    print(f"{len(states)} packages, {list(states.values()).count('done')} done. Ready: {' '.join(ready)}")


if __name__ == "__main__":
    check(Path(sys.argv[1] if len(sys.argv) > 1 else "roadmap/work.md"))

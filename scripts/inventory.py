#!/usr/bin/env python3
"""Verify the Package 801 profile inventory ledger and render roadmap/inventory.md."""
from collections import Counter, defaultdict
import json
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parent.parent
INVENTORY_JSON = ROOT / "roadmap/inventory.json"
INVENTORY_MD = ROOT / "roadmap/inventory.md"
WORK_MD = ROOT / "roadmap/work.md"


def load_work_states(path=WORK_MD):
    states = {}
    for line in path.read_text().splitlines():
        if not line.startswith("|") or line.startswith(("| ID |", "| --- ")):
            continue
        fields = [s.strip() for s in line.split("|")[1:-1]]
        if len(fields) == 5 and re.fullmatch(r"[0-8][0-9]{2}", fields[0]):
            states[fields[0]] = fields[2]
    return states


def load_public_exports():
    sys.path.insert(0, str(ROOT / "tests"))
    import run as test_run
    startup = {"_start", "__dso_handle", "__npk_fini", "__npk_secure", "__npk_signal_frame", "__npk_vdso", "__npk_relocate",
               "environ", "getpagesize"}
    return set(test_run.PUBLIC) | startup


def eval_guard(cond, prof):
    if not cond or cond == "unconditional":
        return True
    vals = {
        "__NPK_C23": prof == "c23",
        "__NPK_C2X": prof == "c23",
        "__NPK_GNU": prof == "gnu",
        "__NPK_DEFAULT": prof in ("gnu", "default", "bsd"),
        "__NPK_LFS64": prof in ("gnu", "lfs64"),
        "__NPK_HAS_POSIX": prof.startswith("posix"),
        "__NPK_HAS_XOPEN": prof.startswith("xopen"),
        "__NPK_POSIX_ANY": prof in ("gnu", "default", "bsd") or prof.startswith("posix") or prof.startswith("xopen"),
    }
    pver = {"posix1995": 199506, "posix2001": 200112, "posix2008": 200809, "posix2024": 202405, "default": 200809, "bsd": 200809}.get(prof, 0)
    xver = {"xopen500": 500, "xopen600": 600, "xopen700": 700, "xopen800": 800}.get(prof, 0)
    # _XOPEN_SOURCE selects the matching POSIX.1 issue, as in bits/features.h.
    pver = pver or {500: 199506, 600: 200112, 700: 200809, 800: 202405}.get(xver, 0)
    expr = re.sub(r"__NPK_POSIX\((\d+)L?\)", lambda m: str(pver >= int(m.group(1))), cond)
    expr = re.sub(r"__NPK_XOPEN\((\d+)\)", lambda m: str(xver >= int(m.group(1))), expr)
    for k, v in vals.items():
        expr = re.sub(rf"\b{k}\b", str(v), expr)
    expr = expr.replace("&&", " and ").replace("||", " or ").replace("!", " not ")
    return bool(eval(expr, {"__builtins__": {}}))


def load_inventory(path=INVENTORY_JSON):
    return json.loads(path.read_text())


def verify(data, check_doc=True):
    profiles = data["profiles"]
    headers = data["headers"]
    decls = data["declarations"]
    private = data["private_exports"]
    work = load_work_states()

    # 1. Verify every header on disk (excluding bits/) is inventoried and no 'open' header exists yet
    disk_headers = sorted(
        str(p.relative_to(ROOT / "include"))
        for p in (ROOT / "include").rglob("*.h")
        if not str(p.relative_to(ROOT / "include")).startswith("bits/")
    )
    missing_from_ledger = sorted(set(disk_headers) - set(headers))
    if missing_from_ledger:
        sys.exit(f"inventory error: headers on disk missing from roadmap/inventory.json: {missing_from_ledger}")

    for hname, hmeta in headers.items():
        st = hmeta["status"]
        if st not in ("verified", "partial", "open", "unsupported"):
            sys.exit(f"inventory error: header {hname} has invalid status {st!r}")
        if hmeta["owner"] not in ("npklibc", "shared-compiler"):
            sys.exit(f"inventory error: header {hname} has invalid owner {hmeta['owner']!r}")
        on_disk = (ROOT / "include" / hname).is_file()
        if st in ("open", "unsupported") and on_disk:
            sys.exit(f"inventory error: header {hname} is marked {st} but exists on disk")
        if st in ("verified", "partial") and not on_disk:
            sys.exit(f"inventory error: header {hname} is marked {st} but is missing from include/")
        if st in ("verified", "unsupported"):
            if hmeta["open_row"] is not None:
                sys.exit(f"inventory error: {st} header {hname} should not have open_row {hmeta['open_row']!r}")
            if st == "unsupported" and (not hmeta.get("option_group") or not hmeta.get("rationale")):
                sys.exit(f"inventory error: unsupported header {hname} requires option_group and rationale")
        else:
            row = hmeta["open_row"]
            if row not in work or work[row] not in ("open", "active"):
                sys.exit(f"inventory error: header {hname} open_row {row!r} is not an open roadmap package")

    # 2. Verify every declaration row: unique (header, name), valid test OR open_row
    seen = set()
    tested_exports = set()
    valid_kinds = {"macro", "type", "tag", "enum", "function", "object"}
    for i, d in enumerate(decls):
        hdr, name, kind, prof, st = d["header"], d["name"], d["kind"], d["profile"], d["status"]
        if hdr not in headers:
            sys.exit(f"inventory error: declaration {i} ({name}) references unknown header {hdr!r}")
        if kind not in valid_kinds:
            sys.exit(f"inventory error: declaration {hdr}:{name} has invalid kind {kind!r}")
        if prof not in profiles:
            sys.exit(f"inventory error: declaration {hdr}:{name} has unknown profile {prof!r}")
        key = (hdr, name)
        if key in seen:
            sys.exit(f"inventory error: duplicate declaration {hdr}:{name}")
        seen.add(key)

        if st == "tested":
            if d.get("open_row") is not None:
                sys.exit(f"inventory error: tested declaration {hdr}:{name} should not set open_row")
            tpath = d.get("test")
            if not tpath or not (ROOT / tpath).is_file():
                sys.exit(f"inventory error: tested declaration {hdr}:{name} has missing test file {tpath!r}")
            if headers[hdr]["status"] in ("open", "unsupported"):
                sys.exit(f"inventory error: tested declaration {hdr}:{name} belongs to {headers[hdr]['status']} header {hdr}")
            if kind in ("function", "object") or name == "setjmp":
                tested_exports.add(name)
            guard = d.get("guard")
            if guard and guard != "unconditional":
                if not eval_guard(guard, prof):
                    sys.exit(f"inventory error: guard {guard!r} hides {hdr}:{name} in its own profile {prof}")
                for hp in d.get("hidden_in", []):
                    if hp not in profiles:
                        sys.exit(f"inventory error: unknown hidden_in profile {hp!r} on {hdr}:{name}")
                    if eval_guard(guard, hp):
                        sys.exit(f"inventory error: guard {guard!r} exposes {hdr}:{name} in hidden_in profile {hp}")
        elif st == "unsupported":
            if d.get("open_row") is not None:
                sys.exit(f"inventory error: unsupported declaration {hdr}:{name} should not set open_row")
            if not d.get("option_group") or not d.get("rationale"):
                sys.exit(f"inventory error: unsupported declaration {hdr}:{name} requires option_group and rationale")
        elif st == "open":
            row = d.get("open_row")
            if row not in work or work[row] not in ("open", "active"):
                sys.exit(f"inventory error: open declaration {hdr}:{name} open_row {row!r} is not an open roadmap package")
        else:
            sys.exit(f"inventory error: declaration {hdr}:{name} has invalid status {st!r}")

    # 3. Verify 100% export accounting against tests/run.py PUBLIC + startup
    exports = load_public_exports()
    accounted = tested_exports | set(private)
    missing_exports = sorted(exports - accounted)
    extra_exports = sorted(accounted - exports)
    if missing_exports:
        sys.exit(f"inventory error: exported symbols missing from roadmap/inventory.json: {missing_exports}")
    if extra_exports:
        sys.exit(f"inventory error: non-exported symbols listed as tested/private: {extra_exports}")

    # 4. Verify rendered markdown matches roadmap/inventory.md byte for byte
    rendered = render_markdown(data)
    if check_doc:
        if not INVENTORY_MD.is_file() or INVENTORY_MD.read_text() != rendered:
            sys.exit("inventory error: roadmap/inventory.md is out of sync with roadmap/inventory.json (run scripts/inventory.py --write-doc)")

    return {
        "headers": len(headers),
        "headers_present": sum(1 for h in headers.values() if h["status"] in ("verified", "partial")),
        "headers_unsupported": sum(1 for h in headers.values() if h["status"] == "unsupported"),
        "headers_open": sum(1 for h in headers.values() if h["status"] == "open"),
        "decls": len(decls),
        "tested": sum(1 for d in decls if d["status"] == "tested"),
        "unsupported": sum(1 for d in decls if d["status"] == "unsupported"),
        "open": sum(1 for d in decls if d["status"] == "open"),
        "exports": len(exports),
        "private": len(private),
    }


def render_markdown(data):
    profiles = data["profiles"]
    headers = data["headers"]
    decls = data["declarations"]
    private = data["private_exports"]

    by_hdr = defaultdict(lambda: {"tested": 0, "open": 0, "unsupported": 0})
    by_open_row = defaultdict(list)
    by_std = Counter()
    for hname, hmeta in headers.items():
        by_std[(hmeta["standard"], hmeta["status"])] += 1
    for d in decls:
        by_hdr[d["header"]][d["status"]] += 1
        if d["status"] == "open":
            by_open_row[d["open_row"]].append(d)

    total_h = len(headers)
    present_h = sum(1 for h in headers.values() if h["status"] in ("verified", "partial"))
    unsup_h = sum(1 for h in headers.values() if h["status"] == "unsupported")
    open_h = sum(1 for h in headers.values() if h["status"] == "open")
    tested_d = sum(1 for d in decls if d["status"] == "tested")
    unsup_d = sum(1 for d in decls if d["status"] == "unsupported")
    open_d = sum(1 for d in decls if d["status"] == "open")
    guarded_d = sum(1 for d in decls if d.get("hidden_in"))

    lines = [
        "# Profile and declaration inventory",
        "",
        "Generated from [inventory.json](inventory.json) by `scripts/inventory.py`. "
        "Every required header, macro, type, tag, enum constant, function and object "
        "has either a verified test entry, an explicit unsupported optional-group record, "
        "or an open row pointing to an active Stage 8 package. See also the "
        "[POSIX option-group, alias and consumer support matrix](../docs/posix-matrix.md).",
        "",
        "## Summary",
        "",
        "| Metric | Count |",
        "| --- | ---: |",
        f"| Inventoried headers (present / unsupported / open) | {total_h} ({present_h} / {unsup_h} / {open_h}) |",
        f"| Inventoried declarations (tested / unsupported / open) | {len(decls)} ({tested_d} / {unsup_d} / {open_d}) |",
        f"| Feature-guarded declarations with isolation checks | {guarded_d} |",
        f"| Exported ABI symbols accounted for (public / private+startup) | {len(load_public_exports())} ({len(load_public_exports()) - len(private)} / {len(private)}) |",
        f"| Open items assigned to package 802 (C17 gaps) | {len(by_open_row['802'])} |",
        f"| Open items assigned to package 803 (C23 delta) | {len(by_open_row['803'])} |",
        f"| Open items assigned to package 804 (POSIX/GNU/BSD gaps) | {len(by_open_row['804'])} |",
        "",
        "## Caller profiles",
        "",
        "| Profile | Compiler flags | Scope |",
        "| --- | --- | --- |",
    ]
    for pname, pmeta in profiles.items():
        flags = " ".join(pmeta["flags"])
        lines.append(f"| `{pname}` | `{flags}` | {pmeta['description']} |")

    lines += [
        "",
        "## Compiler-header ownership reconciliation (packages 802-803)",
        "",
        "npklibc owns all 29 ISO C17 headers plus `<stdc-predef.h>` and the C23 headers "
        "`<stdbit.h>` and `<stdckdint.h>`. Callers using `-nostdinc -Iinclude` get npklibc's "
        "headers exclusively; callers needing compiler target intrinsic headers (such as "
        "`<emmintrin.h>` or `<tmmintrin.h>`) place `-isystem include` ahead of the compiler "
        "resource directory so dynamic `FLT_ROUNDS`, addressable `<stdatomic.h>` and `<stdbit.h>` "
        "functions, POSIX `<limits.h>` constants and strict C17/C23 hygiene stay uniform across "
        "`npkcee`, GCC and Clang.",
        "",
        "| Header | Standard | Status | Target package | Notes |",
        "| --- | --- | --- | --- | --- |",
    ]
    for hname, hmeta in sorted(headers.items()):
        if hmeta["owner"] == "shared-compiler":
            target = hmeta["open_row"] or "-"
            lines.append(f"| `{hname}` | {hmeta['standard']} | {hmeta['status']} | {target} | {hmeta['notes']} |")

    lines += [
        "",
        "## Header inventory",
        "",
        "| Header | Standard | Owner | Status | Tested decls | Unsupported | Open decls | Open row | Notes |",
        "| --- | --- | --- | --- | ---: | ---: | ---: | --- | --- |",
    ]
    for hname, hmeta in sorted(headers.items()):
        counts = by_hdr[hname]
        orow = hmeta["open_row"] or "-"
        lines.append(
            f"| `{hname}` | {hmeta['standard']} | {hmeta['owner']} | {hmeta['status']} | "
            f"{counts['tested']} | {counts['unsupported']} | {counts['open']} | {orow} | {hmeta['notes']} |"
        )

    lines += [
        "",
        "## Unsupported optional POSIX option groups",
        "",
        "| Item | Kind | Option group | Profile | Rationale |",
        "| --- | --- | --- | --- | --- |",
    ]
    for hname, hmeta in sorted(headers.items()):
        if hmeta["status"] == "unsupported":
            lines.append(
                f"| `{hname}` | header | {hmeta['option_group']} | `{hmeta['standard']}` | {hmeta['rationale']} |"
            )
    for d in sorted(decls, key=lambda x: (x["header"], x["name"])):
        if d["status"] == "unsupported":
            lines.append(
                f"| `{d['header']}:{d['name']}` | {d['kind']} | {d['option_group']} | `{d['profile']}` | {d['rationale']} |"
            )

    for pkg, title in (
        ("802", "Open C17 items (package 802)"),
        ("803", "Open C23 delta items (package 803)"),
        ("804", "Open POSIX, GNU and BSD items (package 804)"),
    ):
        lines += [
            "",
            f"## {title}",
            "",
            "| Header | Name | Kind | Profile | Section / notes |",
            "| --- | --- | --- | --- | --- |",
        ]
        for d in sorted(by_open_row[pkg], key=lambda x: (x["header"], x["name"])):
            detail = d.get("section") or d.get("notes") or "-"
            lines.append(f"| `{d['header']}` | `{d['name']}` | {d['kind']} | `{d['profile']}` | {detail} |")

    lines.append("")
    return "\n".join(lines)


def main():
    write_doc = "--write-doc" in sys.argv
    data = load_inventory()
    if write_doc:
        INVENTORY_MD.write_text(render_markdown(data))
    stats = verify(data, check_doc=not write_doc)
    print(
        f"Inventory verified: {stats['headers']} headers ({stats['headers_present']} present, "
        f"{stats['headers_unsupported']} unsupported, {stats['headers_open']} open), "
        f"{stats['decls']} declarations ({stats['tested']} tested, {stats['unsupported']} unsupported, "
        f"{stats['open']} open), {stats['exports']} exports accounted for"
    )


if __name__ == "__main__":
    main()

"""Automated Package 801 profile inventory, namespace hygiene and feature-guard checks."""
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))
import inventory

from cc import LOCAL, WARNINGS

# Standard C17 section 7.31 permits implementations to define additional macros matching
# these reserved prefixes in <errno.h> and <signal.h>.
C17_RESERVED_MACRO_PREFIXES = {
    "errno.h": (re.compile(r"^E[0-9A-Z]"),),
    "signal.h": (re.compile(r"^SIG[A-Z_]"),),
}

# Standard C17 headers that are specified to include another C17 header.
C17_INHERITED_HEADERS = {
    "inttypes.h": ("stdint.h",),
    "tgmath.h": ("math.h", "complex.h"),
    "threads.h": ("time.h",),
}

# Macros that become C23 keywords rather than object-like macros when __STDC_VERSION__ >= 202311L.
C23_KEYWORDS = {"bool", "true", "false", "static_assert", "thread_local"}

# Tags/types that are opaque or forward-declared in a given header (check pointer size).
OPAQUE_IN_HEADER = {
    ("stdio.h", "FILE"),
    ("wchar.h", "struct tm"),
}


def compiler_supports_c23(cc):
    p = subprocess.run(
        [cc, "-std=c23", "-E", "-P", "-x", "c", "-"],
        input="#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L\nOK\n#endif\n",
        text=True, capture_output=True,
    )
    return p.returncode == 0 and "OK" in p.stdout


def compile_stdin(cc, flags, source, label):
    if cc == "npkcee":
        cmd = [cc, *flags, "-ffreestanding", "-fno-builtin", "-nostdinc", "-Iinclude", "-c", "-o", "/dev/null", "-x", "c", "-"]
    else:
        cmd = [cc, *flags, "-Wall", "-Wextra", "-Wundef", "-Werror", "-fno-builtin", "-nostdinc", "-Iinclude",
               "-Wno-unused-value", "-fsyntax-only", "-x", "c", "-"]
    p = subprocess.run(cmd, input=source, text=True, capture_output=True)
    if p.returncode != 0:
        err = (p.stderr or p.stdout).strip().splitlines()
        for line in err[:6]:
            print(line, file=sys.stderr)
        raise SystemExit(f"profile check failed ({cc} {label})")


def check_standalone_and_wundef(compilers):
    all_headers = sorted(str(p.relative_to(ROOT / "include")) for p in (ROOT / "include").rglob("*.h"))
    jobs = []
    # Run non-C23 profiles in compiler order, then C23 with pinned Clang first so
    # GCC 13 (no -std=c23) vs GCC 15 never changes which compiler reports a C23 fault.
    for cc in compilers:
        for pname, flags in (
            ("c17", ["-std=c17"]),
            ("posix2008", ["-std=c17", "-D_POSIX_C_SOURCE=200809L"]),
            ("xopen_empty", ["-std=c17", "-D_XOPEN_SOURCE="]),
            ("gnu", ["-std=c17", "-D_GNU_SOURCE"]),
        ):
            for h in all_headers:
                src = f"#include <{h}>\n#include <{h}>\nint __npk_tu_ok;\n"
                jobs.append((cc, flags, src, f"standalone {h} [{pname}]"))
    c23_compilers = [cc for cc in ("clang", "npkcee", "gcc") if cc in compilers and compiler_supports_c23(cc)]
    for cc in c23_compilers:
        for h in all_headers:
            src = f"#include <{h}>\n#include <{h}>\nint __npk_tu_ok;\n"
            jobs.append((cc, ["-std=c23"], src, f"standalone {h} [c23]"))

    def run_job(job):
        compile_stdin(*job)

    with ThreadPoolExecutor(max_workers=4) as pool:
        for _ in pool.map(run_job, jobs):
            pass
    return len(all_headers), len(jobs)


def check_header_order(data, compilers):
    c17_headers = sorted(
        h for h, m in data["headers"].items()
        if m["standard"] == "C17" and m["status"] != "open"
    )
    all_pub = sorted(h for h, m in data["headers"].items() if m["status"] != "open")
    for cc in compilers:
        for order_name, seq in (("forward", c17_headers), ("reverse", list(reversed(c17_headers)))):
            src = "".join(f"#include <{h}>\n" for h in seq) + "int __npk_order_ok;\n"
            compile_stdin(cc, ["-std=c17"], src, f"c17 {order_name} order")
        for pname, flags in (("posix2008", ["-std=c17", "-D_POSIX_C_SOURCE=200809L"]),
                             ("gnu", ["-std=c17", "-D_GNU_SOURCE"])):
            for order_name, seq in (("forward", all_pub), ("reverse", list(reversed(all_pub)))):
                src = "".join(f"#include <{h}>\n" for h in seq) + "int __npk_order_ok;\n"
                compile_stdin(cc, flags, src, f"{pname} {order_name} order")


def check_c17_macro_hygiene(data):
    c17_headers = sorted(
        h for h, m in data["headers"].items()
        if m["standard"] == "C17" and m["status"] != "open"
    )
    allowed_by_hdr = defaultdict(set)
    for d in data["declarations"]:
        if d["profile"] == "c17" and d["status"] == "tested" and d["kind"] in ("macro", "object"):
            allowed_by_hdr[d["header"]].add(d["name"])
    # Apply C17 header inheritance (inttypes -> stdint, tgmath -> math+complex, threads -> time)
    for hdr, bases in C17_INHERITED_HEADERS.items():
        for b in bases:
            allowed_by_hdr[hdr].update(allowed_by_hdr[b])
    # Function-like standard macros backing C17 addressable functions in <stdatomic.h>
    allowed_by_hdr["stdatomic.h"].update({
        "atomic_thread_fence", "atomic_signal_fence",
        "atomic_flag_test_and_set", "atomic_flag_test_and_set_explicit",
        "atomic_flag_clear", "atomic_flag_clear_explicit",
    })

    base_out = subprocess.check_output(
        ["gcc", "-std=c17", "-nostdinc", "-Iinclude", "-dM", "-E", "-x", "c", "-"],
        input="", text=True,
    )
    base_macros = {m.group(1) for m in re.finditer(r"^#define ([A-Za-z_][A-Za-z0-9_]*)", base_out, re.M)}

    for h in c17_headers:
        out = subprocess.check_output(
            ["gcc", "-std=c17", "-nostdinc", "-Iinclude", "-dM", "-E", "-x", "c", "-"],
            input=f"#include <{h}>\n", text=True,
        )
        defined = {m.group(1) for m in re.finditer(r"^#define ([A-Za-z_][A-Za-z0-9_]*)", out, re.M)}
        public = sorted(x for x in (defined - base_macros) if not x.startswith(("NPKLIBC_", "__", "_NPK")))
        prefixes = C17_RESERVED_MACRO_PREFIXES.get(h, ())
        leaks = [
            m for m in public
            if m not in allowed_by_hdr[h] and not any(rx.match(m) for rx in prefixes)
        ]
        if leaks:
            raise SystemExit(f"strict C17 macro leak in <{h}>: {leaks}")

    # Verify strict C17 non-macro namespace hygiene explicitly (tm_gmtoff/tm_zone, sigset_t, va_list, pthread_t)
    hygiene_cases = [
        ("time.h struct tm strict C17 fields",
         "#define tm_gmtoff 111\n#define tm_zone 222\n#include <time.h>\n"
         "_Static_assert(sizeof(struct tm) == 56, \"tm size\");\n"),
        ("signal.h hides sigset_t in strict C17",
         "#include <signal.h>\nint sigset_t;\n"),
        ("stdio.h hides va_list and offsetof in strict C17",
         "#include <stdio.h>\nint va_list, offsetof, ptrdiff_t, wchar_t, max_align_t;\n"),
        ("wchar.h hides va_list and offsetof in strict C17",
         "#include <wchar.h>\nint va_list, offsetof, ptrdiff_t, max_align_t;\n"),
        ("threads.h hides pthread types in strict C17",
         "#include <threads.h>\nint pthread_t, pthread_mutex_t, pthread_cond_t, pthread_once_t;\n"),
        ("stdatomic.h hides stdint and stddef types in strict C17",
         "#include <stdatomic.h>\nint int8_t, uint64_t, size_t, ptrdiff_t, offsetof;\n"),
        ("setjmp.h defines setjmp as a macro in strict C17",
         "#include <setjmp.h>\n#ifndef setjmp\n#error setjmp must be a macro\n#endif\n"),
    ]
    for label, src in hygiene_cases:
        compile_stdin("gcc", ["-std=c17"], src, label)
        compile_stdin("clang", ["-std=c17"], src, label)


def check_positive_declarations(data, compilers):
    profiles = data["profiles"]
    # Group tested declarations by (profile, header)
    grouped = defaultdict(list)
    for d in data["declarations"]:
        if d["status"] != "tested":
            continue
        grouped[(d["profile"], d["header"])].append(d)
        # Also verify every guarded declaration is visible in every profile matching its guard
        guard = d.get("guard")
        if guard and guard != "unconditional":
            for pname in profiles:
                if pname != d["profile"] and inventory.eval_guard(guard, pname):
                    grouped[(pname, d["header"])].append(d)

    jobs = []
    has_c23 = {cc: compiler_supports_c23(cc) for cc in compilers}
    for (pname, hdr), items in sorted(grouped.items()):
        cc_order = [cc for cc in ("clang", "npkcee", "gcc") if cc in compilers] if pname == "c23" else list(compilers)
        for cc in cc_order:
            if pname == "c23" and not has_c23[cc]:
                continue
            flags = profiles[pname]["flags"]
            # Deduplicate by (name, kind)
            seen = set()
            lines = [f"#include <{hdr}>", "void __npk_pos_probe(void) {"]
            for d in items:
                key = (d["name"], d["kind"])
                if key in seen:
                    continue
                seen.add(key)
                name, kind = d["name"], d["kind"]
                if kind == "macro":
                    if pname == "c23" and name in C23_KEYWORDS:
                        continue
                    lines.append(f"#ifndef {name}")
                    lines.append(f'#error "missing macro {name} in <{hdr}> [{pname}]"')
                    lines.append("#endif")
                elif kind in ("type", "tag"):
                    if (hdr, name) in OPAQUE_IN_HEADER:
                        lines.append(f"  _Static_assert(sizeof({name} *) == sizeof(void *), \"{hdr}:{name}\");")
                    else:
                        lines.append(f"  _Static_assert(sizeof({name}) > 0, \"{hdr}:{name}\");")
                elif kind == "enum":
                    lines.append(f"  _Static_assert((int)({name}) == (int)({name}), \"{hdr}:{name}\");")
                elif kind == "function":
                    if name == "strtol" or name == "strtoul" or name == "strtoll" or name == "strtoull" \
                            or name == "strtoimax" or name == "strtoumax" \
                            or name == "wcstol" or name == "wcstoul" or name == "wcstoll" or name == "wcstoull" \
                            or name == "wcstoimax" or name == "wcstoumax" or name == "strerror_r":
                        lines.append(f"  (void)(&{name});")
                    else:
                        lines.append(f"  (void)(&({name}));")
                elif kind == "object":
                    lines.append(f"  (void)(&{name});")
            lines.append("}")
            jobs.append((cc, flags, "\n".join(lines) + "\n", f"positive <{hdr}> [{pname}]"))

    with ThreadPoolExecutor(max_workers=4) as pool:
        for _ in pool.map(lambda j: compile_stdin(*j), jobs):
            pass
    return len(jobs)


def check_negative_isolation(data, compilers):
    profiles = data["profiles"]
    # Group guarded declarations by (hidden_profile, header)
    hidden = defaultdict(list)
    for d in data["declarations"]:
        if d["status"] != "tested":
            continue
        for hp in d.get("hidden_in", []):
            hidden[(hp, d["header"])].append(d)

    jobs = []
    has_c23 = {cc: compiler_supports_c23(cc) for cc in compilers}
    for (hp, hdr), items in sorted(hidden.items()):
        cc_order = [cc for cc in ("clang", "npkcee", "gcc") if cc in compilers] if hp == "c23" else list(compilers)
        for cc in cc_order:
            if hp == "c23" and not has_c23[cc]:
                continue
            flags = profiles[hp]["flags"]
            lines = [f"#include <{hdr}>"]
            seen = set()
            for d in items:
                name, kind = d["name"], d["kind"]
                if (name, kind) in seen:
                    continue
                seen.add((name, kind))
                if kind == "macro":
                    lines.append(f"#ifdef {name}")
                    lines.append(f'#error "leaked macro {name} from <{hdr}> in [{hp}]"')
                    lines.append("#endif")
                elif kind in ("function", "object", "type"):
                    lines.append(f"extern int {name};")
            lines.append("int __npk_neg_ok;")
            jobs.append((cc, flags, "\n".join(lines) + "\n", f"negative <{hdr}> [{hp}]"))

    with ThreadPoolExecutor(max_workers=4) as pool:
        for _ in pool.map(lambda j: compile_stdin(*j), jobs):
            pass
    return len(jobs)


def exercise(root, suite=False):
    data = inventory.load_inventory()
    stats = inventory.verify(data, check_doc=True)
    compilers = ("npkcee",) if suite else ("gcc", "clang")
    hdr_count, stand_jobs = check_standalone_and_wundef(compilers)
    check_header_order(data, compilers)
    if not suite:
        check_c17_macro_hygiene(data)
    pos_jobs = check_positive_declarations(data, compilers)
    neg_jobs = check_negative_isolation(data, compilers)
    print(
        f"{root} profiles ({'/'.join(compilers)}): {stats['headers']} headers, "
        f"{stats['tested']} tested/{stats['open']} open decls, "
        f"{stand_jobs} standalone/-Wundef, {pos_jobs} positive, {neg_jobs} negative isolation checks passed",
        flush=True,
    )


if __name__ == "__main__":
    exercise(Path("build/O2"), suite="--suite" in sys.argv)

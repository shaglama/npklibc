"""List what the public headers declare, and compare constants and type sizes.

The inventory uses `declared` to prove that no name is missing from it.
`exercise` evaluates every integer constant and the size of every type with
these headers, glibc and musl. A difference has to be listed below."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import json
import os
import re
import subprocess
from cc import MUSL
from profile_checks import compiler_supports_c23

INCLUDE = Path("include")
RESERVED = re.compile(r"_(SC|PC|CS|POSIX|POSIX2|XOPEN)_|_(Exit|exit|Fork|tolower|toupper|longjmp|setjmp|IO[FLN]BF)$")
WORDS = set("""char const double enum extern float int long register restrict short signed static struct union
unsigned void volatile _Alignas _Atomic _Bool _Complex _Noreturn _Thread_local bool complex __restrict __inline
__extension__ __int128 _Float128 __builtin_va_list""".split())

# Values that differ from both references on purpose. A type is recorded as
# its size times 1000 plus its alignment.
LOCAL = {
    # Limits of this implementation.
    "AIO_PRIO_DELTA_MAX": 0, "BUFSIZ": 4096, "INT_FAST16_MAX": 32767, "INT_FAST16_MIN": -32768, "LC_ALL_MASK": 63,
    "NCCS": 19, "NL_ARGMAX": 64, "NL_LANGMAX": 255, "PTHREAD_STACK_MIN": 16384, "RTSIG_MAX": 31, "SIGSTKSZ": 32768,
    "TMP_MAX": 1073741824, "TZNAME_MAX": 30, "UINT_FAST16_MAX": 65535,
    # Types with a smaller private layout, documented in docs/abi.md.
    "struct aiocb": 144008, "atomic_int_fast16_t": 2002, "atomic_int_fast32_t": 4004, "atomic_uint_fast16_t": 2002,
    "atomic_uint_fast32_t": 4004, "cnd_t": 32008, "int_fast16_t": 2002, "jmp_buf": 88008,
    "posix_spawn_file_actions_t": 24008, "posix_spawnattr_t": 32008, "pthread_attr_t": 40008,
    "pthread_barrier_t": 16004, "pthread_cond_t": 32008, "pthread_rwlock_t": 8004, "pthread_rwlockattr_t": 4004,
    "regex_t": 32008, "sem_t": 16008, "struct sigaction": 32008, "sigjmp_buf": 88008, "sigset_t": 8008, "struct termios": 36004,
    "ucontext_t": 304008, "uint_fast16_t": 2002,
    # Option groups that are absent, and the 2024 edition.
    "_CS_POSIX_V7_THREADS_CFLAGS": 1202, "_CS_POSIX_V7_THREADS_LDFLAGS": 1203, "_POSIX2_CHAR_TERM": -1,
    "_POSIX2_C_DEV": -1, "_POSIX2_LOCALEDEF": -1, "_POSIX2_SW_DEV": -1, "_POSIX_PRIORITIZED_IO": -1,
    "_POSIX_THREAD_PRIO_INHERIT": -1, "_POSIX_THREAD_PRIO_PROTECT": -1, "_POSIX_THREAD_PROCESS_SHARED": -1,
    "_POSIX_THREAD_ROBUST_PRIO_INHERIT": -1, "_XOPEN_REALTIME": -1, "_XOPEN_REALTIME_THREADS": -1,
    "_XOPEN_VERSION": 800,
}
LOCAL.update((name, 202405) for name in """
_POSIX2_C_BIND _POSIX2_VERSION _POSIX_ADVISORY_INFO _POSIX_ASYNCHRONOUS_IO _POSIX_BARRIERS
_POSIX_CLOCK_SELECTION _POSIX_CPUTIME _POSIX_FSYNC _POSIX_IPV6 _POSIX_MAPPED_FILES _POSIX_MEMLOCK
_POSIX_MEMLOCK_RANGE _POSIX_MEMORY_PROTECTION _POSIX_MESSAGE_PASSING _POSIX_MONOTONIC_CLOCK
_POSIX_PRIORITY_SCHEDULING _POSIX_RAW_SOCKETS _POSIX_READER_WRITER_LOCKS _POSIX_REALTIME_SIGNALS
_POSIX_SEMAPHORES _POSIX_SHARED_MEMORY_OBJECTS _POSIX_SPAWN _POSIX_SPIN_LOCKS _POSIX_SYNCHRONIZED_IO
_POSIX_THREADS _POSIX_THREAD_ATTR_STACKADDR _POSIX_THREAD_ATTR_STACKSIZE _POSIX_THREAD_CPUTIME
_POSIX_THREAD_PRIORITY_SCHEDULING _POSIX_THREAD_SAFE_FUNCTIONS _POSIX_TIMEOUTS _POSIX_TIMERS _POSIX_VERSION
""".split())


def public(name):
    name = name.split()[-1]  # a tag follows its keyword
    return not name.startswith(("NPKLIBC_", "_")) or bool(RESERVED.match(name))


def file_scope(text):
    """Return {name: kind} for the declarations in preprocessed C."""
    found = {}
    nested = r"\((?:[^()]|\((?:[^()]|\([^()]*\))*\))*\)"
    text = re.sub(r"(?:__attribute__|__asm__|_Alignas|_Static_assert)\s*" + nested, " ", text)
    for m in re.finditer(r"\b(struct|union)\s+(\w+)\s*[{;]", text):
        found[" ".join(m.groups())] = "tag"
    for m in re.finditer(r"\benum(?:\s+(\w+))?\s*\{([^}]*)\}", text):
        if m.group(1):
            found["enum " + m.group(1)] = "tag"
        found.update((item.split("=")[0].strip(), "enum") for item in m.group(2).split(",") if item.strip())
    count = 1
    while count:
        text, count = re.subn(r"\{[^{}]*\}", "@", text)
    for item in re.split(r";|(?<=\))\s*@", text):
        item = " ".join(item.split())
        pointer = re.search(r"\(\s*\*\s*(\w+)\s*(?:\)|\()", item)
        if item.startswith(("typedef", "__extension__ typedef")):
            if pointer:
                found.setdefault(pointer.group(1), "type")
                continue
            names = re.findall(r"\w+", re.sub(r"\[[^\]]*\]|" + nested, " ", item))
            if names and names[-1] not in WORDS:
                found[names[-1]] = "type"
        elif "(" in item:
            m = re.search(r"(\w+)\s*\(", item)
            if m and m.group(1) in WORDS:
                m = pointer
            if m:
                found.setdefault(m.group(1), "function")
        elif item.startswith("extern"):
            for part in re.sub(r"\[[^\]]*\]", " ", item).split(","):
                found.setdefault(re.findall(r"\w+", part)[-1], "object")
    return found


def preprocess(header, flags):
    p = subprocess.run(["gcc", *flags, "-ffreestanding", "-nostdinc", "-I" + str(INCLUDE), "-E", "-dD", "-x", "c", "-"],
                       input=f"#include <{header}>\n", capture_output=True, text=True)
    if p.returncode:
        raise SystemExit(f"<{header}> does not compile with {' '.join(flags)}: {p.stderr}")
    return p.stdout


def declared(header, flags, nested=False):
    """Return the public names from the header itself and its bits files, or
    from every header that it includes."""
    found, lines, here = {}, [], False
    for line in preprocess(header, flags).splitlines():
        m = re.match(r'# \d+ "([^"]*)"', line)
        if m:
            here = m.group(1) == f"{INCLUDE}/{header}" or m.group(1).startswith(f"{INCLUDE}/" + ("" if nested else "bits/"))
        elif here and line.startswith("#define"):
            found[re.match(r"#define (\w+)", line).group(1)] = "macro"
        elif here and not line.startswith("#"):
            lines.append(line)
    for name, kind in file_scope("\n".join(lines)).items():
        found.setdefault(name, kind)
    return {name: kind for name, kind in found.items() if public(name)}


def all_headers():
    return sorted(str(p.relative_to(INCLUDE)) for p in INCLUDE.rglob("*.h") if "bits/" not in str(p))


def evaluate(header, names, search):
    """Evaluate integer constants, or sizes with alignment, in one unit. Drop
    the lines that the compiler rejects, which are not constants or types."""
    rows = []
    for name, kind in sorted(names.items()):
        if kind in ("macro", "enum"):
            rows.append((name, f"(long long)({name})"))
        elif kind in ("type", "tag"):
            rows.append((name, f"(long long)(sizeof({name})*1000+_Alignof({name}))"))
    while rows:
        text = "\n".join(f"static const long long v{i} __attribute__((used,section(\"v\"))) = "
                         f"__builtin_choose_expr(__builtin_constant_p({e}),{e},(void)0);"
                         for i, (_, e) in enumerate(rows))
        p = subprocess.run(["gcc", "-std=gnu17", "-D_GNU_SOURCE", "-w", "-O0", "-fmax-errors=0", "-fno-diagnostics-show-caret",
                            "-fno-toplevel-reorder", *search, "-S", "-o", "-", "-x", "c", "-"],
                           input=f"#include <{header}>\n#line 1 \"rows\"\n{text}\n", capture_output=True, text=True)
        if p.returncode == 0:
            values = re.findall(r"^v(\d+):\n\t\.(quad|zero)\t(-?\d+)", p.stdout, re.M)
            return {rows[int(i)][0]: int(v) if d == "quad" else 0 for i, d, v in values}
        bad = {int(n) - 1 for n in re.findall(r"^rows:(\d+):.*error:", p.stderr, re.M)}
        if not bad:
            return None  # the reference has no such header
        rows = [row for i, row in enumerate(rows) if i not in bad]
    return {}


def compare(header):
    names = declared(header, ["-std=gnu17", "-D_GNU_SOURCE"])
    mine = evaluate(header, names, ["-ffreestanding", "-nostdinc", "-I" + str(INCLUDE)])
    glibc = evaluate(header, names, [])
    musl = evaluate(header, names, ["-nostdinc", "-isystem", str(MUSL / "include/x86_64-linux-musl")])
    return header, mine, glibc or {}, musl or {}


def ledger(data, supported=lambda profile: True):
    """Compare roadmap/inventory.json with the headers in every profile.
    Return names that it lacks as {name: (header, kind, profile)} and rows
    whose header does not declare them in the recorded profile."""
    profiles = [p for p in data["profiles"] if supported(p)]
    headers = [h for h, meta in data["headers"].items() if meta["status"] != "unsupported"]
    jobs = [(h, p) for h in headers for p in profiles]
    with ThreadPoolExecutor(min(6, os.cpu_count() or 1)) as pool:
        rows = dict(zip(jobs, pool.map(lambda j: declared(j[0], data["profiles"][j[1]]["flags"], True), jobs)))
        own = dict(zip(headers, pool.map(lambda h: declared(h, ["-std=gnu17", "-D_GNU_SOURCE"]), headers)))
    listed = {d["name"] for d in data["declarations"]}
    missing, wrong = {}, []
    for (header, profile), found in rows.items():
        for name, kind in found.items():
            if name not in listed and name not in missing:
                owner = next((h for h in headers if name in own[h] and name in rows[h, profile]), header)
                missing[name] = (owner, kind, profile)
    for d in data["declarations"]:
        if d["status"] == "tested" and d["profile"] in profiles and d["name"] not in rows[d["header"], d["profile"]]:
            if public(d["name"]):
                wrong.append(f"<{d['header']}> does not declare {d['name']} in {d['profile']}")
        elif d["status"] == "unsupported" and any(d["name"] in rows[d["header"], p] for p in profiles if d["header"] in headers):
            wrong.append(f"<{d['header']}> declares {d['name']}, which is recorded as unsupported")
    return missing, wrong


def check_ledger():
    data = json.loads(Path("roadmap/inventory.json").read_text())
    missing, wrong = ledger(data, lambda p: p != "c23" or compiler_supports_c23("gcc"))
    bad = [f"<{h}> {name} ({kind}, {profile}) is not in roadmap/inventory.json" for name, (h, kind, profile) in missing.items()]
    if bad + wrong:
        raise SystemExit("\n".join(bad + wrong))


def check_default():
    """A GNU dialect without any macro means _DEFAULT_SOURCE, as in glibc and
    musl. Any POSIX or X/Open macro and strict ISO C turn that off."""
    same = (["-std=gnu17"], ["-std=c17", "-D_DEFAULT_SOURCE"], ["-std=c17", "-D_BSD_SOURCE"],
            ["-std=gnu17", "-D_DEFAULT_SOURCE", "-D_POSIX_C_SOURCE=200112L"])
    strict = (["-std=c17", "-D_POSIX_C_SOURCE=200809L"], ["-std=gnu17", "-D_POSIX_C_SOURCE=200809L"])
    with ThreadPoolExecutor(min(6, os.cpu_count() or 1)) as pool:
        for group in (same, strict):
            jobs = [(h, flags) for h in all_headers() for flags in group]
            rows = list(pool.map(lambda j: declared(*j, True), jobs))
            for i in range(0, len(jobs), len(group)):
                for (header, flags), found in zip(jobs[i + 1:i + len(group)], rows[i + 1:i + len(group)]):
                    if found != rows[i]:
                        names = " ".join(sorted(found.items() ^ rows[i].items())[0])
                        raise SystemExit(f"<{header}> with {flags} and with {group[0]} differ: {names}")


def exercise(root):
    """Every declared name is in the inventory. Every value must equal glibc's
    or musl's, or the local value above. Names that neither reference has are
    new in POSIX.1-2024."""
    check_ledger()
    check_default()
    bad, seen, counts = [], set(), [0, 0, 0]
    with ThreadPoolExecutor(min(6, os.cpu_count() or 1)) as pool:
        for header, mine, glibc, musl in pool.map(compare, all_headers()):
            for name, value in mine.items():
                known = [v[name] for v in (glibc, musl) if name in v]
                counts[0 if value in known else 1 if known else 2] += 1
                if name in LOCAL and value != LOCAL[name]:
                    bad.append(f"<{header}> {name} is {value}, recorded as {LOCAL[name]}")
                elif known and value not in known and name not in LOCAL:
                    bad.append(f"<{header}> {name} is {value}, references have {known}")
                seen.add(name)
    bad += [f"{name} is listed but not declared" for name in LOCAL if name not in seen]
    if bad:
        raise SystemExit("\n".join(bad))
    print(f"{root} headers passed ({counts[0]} values as in glibc or musl, {counts[1]} local, {counts[2]} without a reference)")

"""List what the public headers declare, and compare constants and type sizes.

The inventory uses `declared` to prove that no name is missing from it.
`exercise` evaluates every integer constant and the size of every type with
these headers, glibc and musl. A difference has to be listed below."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os
import re
import subprocess
from cc import MUSL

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
    "aiocb": 144008, "atomic_int_fast16_t": 2002, "atomic_int_fast32_t": 4004, "atomic_uint_fast16_t": 2002,
    "atomic_uint_fast32_t": 4004, "cnd_t": 32008, "int_fast16_t": 2002, "jmp_buf": 88008,
    "posix_spawn_file_actions_t": 24008, "posix_spawnattr_t": 32008, "pthread_attr_t": 40008,
    "pthread_barrier_t": 16004, "pthread_cond_t": 32008, "pthread_rwlock_t": 8004, "pthread_rwlockattr_t": 4004,
    "regex_t": 32008, "sem_t": 16008, "sigaction": 32008, "sigjmp_buf": 88008, "sigset_t": 8008, "termios": 36004,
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
    return not name.startswith(("NPKLIBC_", "_")) or bool(RESERVED.match(name))


def file_scope(text):
    """Return {name: kind} for the declarations in preprocessed C."""
    found = {}
    nested = r"\((?:[^()]|\((?:[^()]|\([^()]*\))*\))*\)"
    text = re.sub(r"(?:__attribute__|__asm__|_Alignas|_Static_assert)\s*" + nested, " ", text)
    for m in re.finditer(r"\b(?:struct|union)\s+(\w+)\s*\{", text):
        found[m.group(1)] = "tag"
    for m in re.finditer(r"\benum(?:\s+(\w+))?\s*\{([^}]*)\}", text):
        if m.group(1):
            found[m.group(1)] = "tag"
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


def declared(header, flags):
    """Return the public names from the header itself and its bits files."""
    found, lines, here = {}, [], False
    for line in preprocess(header, flags).splitlines():
        m = re.match(r'# \d+ "([^"]*)"', line)
        if m:
            here = m.group(1) == f"{INCLUDE}/{header}" or m.group(1).startswith(f"{INCLUDE}/bits/")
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
        elif kind == "type":
            rows.append((name, f"(long long)(sizeof({name})*1000+_Alignof({name}))"))
        elif kind == "tag":
            rows += [(name, f"(long long)(sizeof({t} {name})*1000+_Alignof({t} {name}))") for t in ("struct", "union")]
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


def exercise(root):
    """Every value must equal glibc's or musl's, or the local value below.
    Names that neither reference has are new in POSIX.1-2024."""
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

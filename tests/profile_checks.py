"""Automated Package 801 profile inventory, namespace hygiene and feature-guard checks."""
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))
import inventory

from cc import LOCAL, WARNINGS, compile_c
from loader_checks import program
from pie_checks import PACK, link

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
    ("dirent.h", "DIR"),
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


def compiler_predeclares_nullptr_t(cc):
    # GCC 13 (PR 111703) pre-declares nullptr_t inside cc1 even in strict -std=c17
    # with no headers included; GCC 14+, Clang 20 and npkcee do not.
    if cc == "npkcee":
        cmd = [cc, "-std=c17", "-ffreestanding", "-nostdinc", "-c", "-o", "/dev/null", "-x", "c", "-"]
    else:
        cmd = [cc, "-std=c17", "-nostdinc", "-fsyntax-only", "-x", "c", "-"]
    p = subprocess.run(cmd, input="extern int nullptr_t;\n", text=True, capture_output=True)
    return p.returncode != 0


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
        if m["standard"] == "C17" and m["status"] not in ("open", "unsupported")
    )
    c23_headers = sorted(
        h for h, m in data["headers"].items()
        if m["standard"] in ("C17", "C23") and m["status"] not in ("open", "unsupported")
    )
    all_pub = sorted(h for h, m in data["headers"].items() if m["status"] not in ("open", "unsupported"))
    for cc in compilers:
        for order_name, seq in (("forward", c17_headers), ("reverse", list(reversed(c17_headers)))):
            src = "".join(f"#include <{h}>\n" for h in seq) + "int __npk_order_ok;\n"
            compile_stdin(cc, ["-std=c17"], src, f"c17 {order_name} order")
        for pname, flags in (("posix2008", ["-std=c17", "-D_POSIX_C_SOURCE=200809L"]),
                             ("gnu", ["-std=c17", "-D_GNU_SOURCE"])):
            for order_name, seq in (("forward", all_pub), ("reverse", list(reversed(all_pub)))):
                src = "".join(f"#include <{h}>\n" for h in seq) + "int __npk_order_ok;\n"
                compile_stdin(cc, flags, src, f"{pname} {order_name} order")
    c23_compilers = [cc for cc in ("clang", "npkcee", "gcc") if cc in compilers and compiler_supports_c23(cc)]
    for cc in c23_compilers:
        for order_name, seq in (("forward", c23_headers), ("reverse", list(reversed(c23_headers)))):
            src = "".join(f"#include <{h}>\n" for h in seq) + "int __npk_order_ok;\n"
            compile_stdin(cc, ["-std=c23"], src, f"c23 {order_name} order")


def check_c17_macro_hygiene(data):
    c17_headers = sorted(
        h for h, m in data["headers"].items()
        if m["standard"] == "C17" and m["status"] not in ("open", "unsupported")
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
    predecl_nullptr = {cc: compiler_predeclares_nullptr_t(cc) for cc in compilers}
    for (hp, hdr), items in sorted(hidden.items()):
        cc_order = [cc for cc in ("clang", "npkcee", "gcc") if cc in compilers] if (hp == "c23" or hdr == "stddef.h") else list(compilers)
        for cc in cc_order:
            if hp == "c23" and not has_c23[cc]:
                continue
            flags = profiles[hp]["flags"]
            lines = [f"#include <{hdr}>", "struct __npk_neg_probe { int __x; };"]
            seen = set()
            for d in items:
                name, kind = d["name"], d["kind"]
                if (name, kind) in seen:
                    continue
                if name == "nullptr_t" and predecl_nullptr[cc]:
                    continue
                seen.add((name, kind))
                if kind == "macro":
                    lines.append(f"#ifdef {name}")
                    lines.append(f'#error "leaked macro {name} from <{hdr}> in [{hp}]"')
                    lines.append("#endif")
                elif kind in ("function", "object", "type"):
                    lines.append(f"extern struct __npk_neg_probe {name};")
            lines.append("int __npk_neg_ok;")
            jobs.append((cc, flags, "\n".join(lines) + "\n", f"negative <{hdr}> [{hp}]"))

    with ThreadPoolExecutor(max_workers=4) as pool:
        for _ in pool.map(lambda j: compile_stdin(*j), jobs):
            pass
    return len(jobs)


def compiler_include_dir(cc):
    if cc == "npkcee":
        return str((ROOT.parent / "npkcee/include/npkcee").resolve())
    return subprocess.check_output([cc, "-print-file-name=include"], text=True).strip()


def check_compiler_headers(data, compilers):
    # Package 802 exit invariant: all 29 ISO C17 headers present, zero open C17 items.
    open_c17_hdrs = [
        h for h, m in data["headers"].items()
        if m["standard"] == "C17" and m["status"] == "open"
    ]
    if open_c17_hdrs:
        raise SystemExit(f"open C17 headers remain: {open_c17_hdrs}")
    open_c17_decls = [
        f"{d['header']}:{d['name']}" for d in data["declarations"]
        if d["profile"] == "c17" and d["status"] != "tested"
    ]
    if open_c17_decls:
        raise SystemExit(f"open C17 declarations remain: {open_c17_decls}")
    # Package 803 exit invariant: all C23 headers present, zero open C23 items.
    open_c23_hdrs = [
        h for h, m in data["headers"].items()
        if m["standard"] == "C23" and m["status"] == "open"
    ]
    if open_c23_hdrs:
        raise SystemExit(f"open C23 headers remain: {open_c23_hdrs}")
    open_c23_decls = [
        f"{d['header']}:{d['name']}" for d in data["declarations"]
        if d["profile"] == "c23" and d["status"] != "tested"
    ]
    if open_c23_decls:
        raise SystemExit(f"open C23 declarations remain: {open_c23_decls}")
    # Package 804 exit invariant: zero open headers or open declarations remain.
    open_any_hdrs = [h for h, m in data["headers"].items() if m["status"] == "open"]
    if open_any_hdrs:
        raise SystemExit(f"open headers remain: {open_any_hdrs}")
    open_any_decls = [
        f"{d['header']}:{d['name']}" for d in data["declarations"]
        if d["status"] == "open"
    ]
    if open_any_decls:
        raise SystemExit(f"open declarations remain: {open_any_decls}")

    ours_inc = str((ROOT / "include").resolve())
    shared_probe = (
        "#include <complex.h>\n#include <float.h>\n#include <iso646.h>\n"
        "#include <limits.h>\n#include <stdalign.h>\n#include <stdarg.h>\n"
        "#include <stdatomic.h>\n#include <stdbool.h>\n#include <stddef.h>\n"
        "#include <stdint.h>\n#include <stdnoreturn.h>\n#include <tgmath.h>\n"
        "#include <stdio.h>\n#include <stdlib.h>\n#include <string.h>\n"
        "#include <time.h>\n#include <signal.h>\n#include <threads.h>\n"
        "#include <wchar.h>\n#include <inttypes.h>\n"
        "#if defined(_POSIX_C_SOURCE) && (!defined(PATH_MAX) || !defined(SSIZE_MAX))\n"
        "#error \"POSIX limits missing\"\n#endif\n"
        "_Static_assert(sizeof(atomic_flag) == 1, \"atomic_flag\");\n"
        "_Static_assert(sizeof(va_list) == 24, \"va_list\");\n"
        "_Static_assert(sizeof(max_align_t) == 32 && alignof(max_align_t) == 16, \"max_align_t\");\n"
        "memory_order __npk_ord = memory_order_seq_cst;\n"
    )
    simd_tail = (
        "#include <emmintrin.h>\n#include <tmmintrin.h>\n"
        "int __npk_reconcile_ok(void) {\n"
        "  __m128i v = _mm_abs_epi32(_mm_setzero_si128()); (void)v;\n"
        "  double _Complex z = CMPLX(1.0, 2.0);\n"
        "  return (int)creal(z) + FLT_ROUNDS + CHAR_BIT;\n"
        "}\n"
    )
    tgmath_undef = (
        "#include <tgmath.h>\n#undef complex\n"
        "int __npk_tg_undef(void) {\n"
        "  int complex = 5;\n"
        "  float _Complex z = CMPLXF(3.0f, 4.0f);\n"
        "  _Static_assert(_Generic(fabs(z), float: 1, default: 0), \"cabsf\");\n"
        "  _Static_assert(_Generic(sqrt(z), float _Complex: 1, default: 0), \"csqrtf\");\n"
        "  return complex + (int)crealf(z);\n"
        "}\n"
    )
    vec_va = (
        "#include <stdarg.h>\n"
        "typedef int __npk_v4si __attribute__((vector_size(16)));\n"
        "int __npk_vec_va(int n, ...) {\n"
        "  va_list ap; va_start(ap, n);\n"
        "  __npk_v4si v = va_arg(ap, __npk_v4si);\n"
        "  va_end(ap);\n"
        "  return v[0] + v[3] + n;\n"
        "}\n"
    )
    predef_check = (
        "#include <stdc-predef.h>\n"
        "#if !defined(__STDC_ISO_10646__) || __STDC_ISO_10646__ < 201706L\n"
        "#error \"__STDC_ISO_10646__ missing\"\n#endif\n"
        "#if !defined(__STDC_IEC_559__) || __STDC_IEC_559__ != 1\n"
        "#error \"__STDC_IEC_559__ missing\"\n#endif\n"
        "#if !defined(__STDC_UTF_16__) || !defined(__STDC_UTF_32__)\n"
        "#error \"__STDC_UTF_{16,32}__ missing\"\n#endif\n"
        "#ifdef __STDC_IEC_559_COMPLEX__\n"
        "#error \"__STDC_IEC_559_COMPLEX__ must stay undefined without _Imaginary\"\n#endif\n"
        "int __npk_predef_ok;\n"
    )
    atomic_addr = (
        "#include <stdatomic.h>\n"
        "void *__npk_a1 = (void *)(atomic_thread_fence);\n"
        "void *__npk_a2 = (void *)(atomic_signal_fence);\n"
        "void *__npk_a3 = (void *)(atomic_flag_test_and_set);\n"
        "void *__npk_a4 = (void *)(atomic_flag_test_and_set_explicit);\n"
        "void *__npk_a5 = (void *)(atomic_flag_clear);\n"
        "void *__npk_a6 = (void *)(atomic_flag_clear_explicit);\n"
    )

    def run_compile(cc, flags, src, label):
        if cc == "npkcee":
            cmd = [cc, *flags, "-fno-builtin", "-c", "-o", "/dev/null", "-x", "c", "-"]
        else:
            cmd = [cc, *flags, "-Wall", "-Wextra", "-Wundef", "-Werror", "-fno-builtin",
                   "-Wno-unused-value", "-fsyntax-only", "-x", "c", "-"]
        p = subprocess.run(cmd, input=src, text=True, capture_output=True)
        if p.returncode != 0:
            for line in (p.stderr or p.stdout).strip().splitlines()[:6]:
                print(line, file=sys.stderr)
            raise SystemExit(f"compiler header check failed ({cc} {label})")

    for cc in compilers:
        cinc = compiler_include_dir(cc)
        ours_then_cc = ["-nostdinc", "-isystem", ours_inc, "-isystem", cinc]
        cc_then_ours = ["-nostdinc", "-isystem", cinc, "-isystem", ours_inc]

        # 1. Recommended reconciled order (ours-then-cc): npklibc C17 + compiler SIMD intrinsics.
        for pname, pflags in (("c17", ["-std=c17"]), ("posix2008", ["-std=c17", "-D_POSIX_C_SOURCE=200809L"])):
            run_compile(cc, [*pflags, "-mssse3", *ours_then_cc], shared_probe + simd_tail, f"ours-then-cc [{pname}]")
            run_compile(cc, [*pflags, "-mssse3", *cc_then_ours], shared_probe + simd_tail, f"cc-then-ours [{pname}]")

        # 2. Dynamic FLT_ROUNDS and addressable stdatomic functions under ours-then-cc.
        flt_out = subprocess.check_output(
            [cc, "-std=c17", *ours_then_cc, "-E", "-P", "-x", "c", "-"],
            input="#include <float.h>\nFLT_ROUNDS\n", text=True,
        ).strip().splitlines()[-1]
        if "__npk_rounds" not in flt_out:
            raise SystemExit(f"compiler header check failed ({cc} ours-then-cc FLT_ROUNDS={flt_out!r})")
        run_compile(cc, ["-std=c17", *ours_then_cc], atomic_addr, "ours-then-cc stdatomic addressable")

        # 3. #undef complex + tgmath.h, vector varargs, and stdc-predef.h checks.
        run_compile(cc, ["-std=c17", *ours_then_cc], tgmath_undef, "tgmath after #undef complex")
        run_compile(cc, ["-std=c17", *ours_then_cc], vec_va, "stdarg vector varargs")
        run_compile(cc, ["-std=c17", *ours_then_cc], predef_check, "stdc-predef.h")

        # 4. Hosted --sysroot auto-preincludes <stdc-predef.h> on GCC and npkcee;
        #    Clang supports explicit -include stdc-predef.h.
        auto_predef = predef_check.replace("#include <stdc-predef.h>\n", "")
        if cc in ("gcc", "npkcee"):
            with TemporaryDirectory() as tmp:
                usr_inc = Path(tmp) / "usr/include"
                usr_inc.parent.mkdir(parents=True)
                usr_inc.symlink_to(ours_inc)
                run_compile(cc, ["-std=c17", f"--sysroot={tmp}"], auto_predef, "sysroot auto stdc-predef.h")
        elif cc == "clang":
            run_compile(cc, ["-std=c17", *ours_then_cc, "-include", "stdc-predef.h"], auto_predef, "-include stdc-predef.h")

    # 5. Reconcile C23 headers (<stdbit.h>, <stdckdint.h>) alongside compiler SIMD headers.
    c23_probe = (
        "#include <stdbit.h>\n#include <stdckdint.h>\n#include <stddef.h>\n"
        "#include <float.h>\n#include <fenv.h>\n#include <string.h>\n#include <stdlib.h>\n"
        "#include <time.h>\n#include <emmintrin.h>\n"
        "int __npk_c23_reconcile(void) {\n"
        "  int r = 0; bool ov = ckd_add(&r, 1, 2);\n"
        "  nullptr_t np = nullptr; (void)np;\n"
        "  unsigned c = stdc_count_ones(7u);\n"
        "  __m128i v = _mm_setzero_si128(); (void)v;\n"
        "  return (int)c + r + (int)ov + (int)memalignment(nullptr);\n"
        "}\n"
    )
    for cc in [c for c in ("clang", "npkcee", "gcc") if c in compilers and compiler_supports_c23(c)]:
        cinc = compiler_include_dir(cc)
        ours_then_cc = ["-nostdinc", "-isystem", ours_inc, "-isystem", cinc]
        cc_then_ours = ["-nostdinc", "-isystem", cinc, "-isystem", ours_inc]
        run_compile(cc, ["-std=c23", "-mssse3", *ours_then_cc], c23_probe, "c23 ours-then-cc")
        run_compile(cc, ["-std=c23", "-mssse3", *cc_then_ours], c23_probe, "c23 cc-then-ours")


def check_c23_negative_compile(compilers):
    c23_compilers = [cc for cc in ("clang", "npkcee", "gcc") if cc in compilers and compiler_supports_c23(cc)]
    c23_cases = [
        ("qchar memchr drops const",
         "#include <string.h>\nvoid *f(const char *s) { void *p = memchr(s, 'a', 1); return p; }\n"),
        ("qchar strchr drops const",
         "#include <string.h>\nchar *f(const char *s) { char *p = strchr(s, 'a'); return p; }\n"),
        ("qchar strrchr drops const",
         "#include <string.h>\nchar *f(const char *s) { char *p = strrchr(s, 'a'); return p; }\n"),
        ("qchar strpbrk drops const",
         "#include <string.h>\nchar *f(const char *s) { char *p = strpbrk(s, \"a\"); return p; }\n"),
        ("qchar strstr drops const",
         "#include <string.h>\nchar *f(const char *s) { char *p = strstr(s, \"a\"); return p; }\n"),
        ("qchar wmemchr drops const",
         "#include <wchar.h>\nwchar_t *f(const wchar_t *s) { wchar_t *p = wmemchr(s, L'a', 1); return p; }\n"),
        ("qchar wcschr drops const",
         "#include <wchar.h>\nwchar_t *f(const wchar_t *s) { wchar_t *p = wcschr(s, L'a'); return p; }\n"),
        ("qchar wcsrchr drops const",
         "#include <wchar.h>\nwchar_t *f(const wchar_t *s) { wchar_t *p = wcsrchr(s, L'a'); return p; }\n"),
        ("qchar wcspbrk drops const",
         "#include <wchar.h>\nwchar_t *f(const wchar_t *s) { wchar_t *p = wcspbrk(s, L\"a\"); return p; }\n"),
        ("qchar wcsstr drops const",
         "#include <wchar.h>\nwchar_t *f(const wchar_t *s) { wchar_t *p = wcsstr(s, L\"a\"); return p; }\n"),
        ("qchar bsearch drops const",
         "#include <stdlib.h>\nint cmp(const void *, const void *);\n"
         "void *f(const int *a, const int *k) { void *p = bsearch(k, a, 1, sizeof(int), cmp); return p; }\n"),
        ("stdbit rejects signed int",
         "#include <stdbit.h>\nunsigned f(void) { return stdc_leading_zeros(1); }\n"),
        ("stdbit rejects signed char",
         "#include <stdbit.h>\nunsigned f(void) { return stdc_count_ones((signed char)1); }\n"),
        ("stdbit rejects bool",
         "#include <stdbit.h>\nunsigned f(void) { return stdc_bit_width(true); }\n"),
        ("stdbit rejects signed long",
         "#include <stdbit.h>\nunsigned long f(void) { return stdc_bit_ceil(1L); }\n"),
        ("stdckdint rejects double",
         "#include <stdckdint.h>\nbool f(void) { int r = 0; return ckd_add(&r, 1.0, 2.0); }\n"),
        ("stdckdint rejects non-pointer dest",
         "#include <stdckdint.h>\nbool f(void) { int r = 0; return ckd_sub(r, 1, 2); }\n"),
        ("stdatomic hides ATOMIC_VAR_INIT in C23",
         "#include <stdatomic.h>\natomic_int x = ATOMIC_VAR_INIT(1);\n"),
    ]
    c17_cases = [
        ("c17 rejects memset_explicit",
         "#include <string.h>\nvoid *f(void *p) { return memset_explicit(p, 0, 1); }\n"),
        ("c17 rejects free_sized",
         "#include <stdlib.h>\nvoid f(void *p) { free_sized(p, 1); }\n"),
        ("c17 rejects free_aligned_sized",
         "#include <stdlib.h>\nvoid f(void *p) { free_aligned_sized(p, 16, 16); }\n"),
        ("c17 rejects memalignment",
         "#include <stdlib.h>\nsize_t f(const void *p) { return memalignment(p); }\n"),
        ("c17 rejects strfromd",
         "#include <stdlib.h>\nint f(char *b) { return strfromd(b, 8, \"%f\", 1.0); }\n"),
        ("c17 rejects fesetexcept",
         "#include <fenv.h>\nint f(void) { return fesetexcept(FE_INEXACT); }\n"),
        ("c17 rejects fetestexceptflag",
         "#include <fenv.h>\nint f(const fexcept_t *p) { return fetestexceptflag(p, FE_INEXACT); }\n"),
        ("c17 rejects timespec_getres",
         "#include <time.h>\nint f(struct timespec *t) { return timespec_getres(t, TIME_UTC); }\n"),
        ("c17 rejects nullptr_t",
         "#include <stddef.h>\nnullptr_t x;\n"),
        ("c17 rejects unreachable",
         "#include <stddef.h>\nvoid f(void) { unreachable(); }\n"),
    ]

    def must_fail(job):
        cc, std, label, src = job
        if cc == "npkcee":
            cmd = [cc, f"-std={std}", "-Werror", "-ffreestanding", "-fno-builtin", "-nostdinc",
                   "-Iinclude", "-c", "-o", "/dev/null", "-x", "c", "-"]
        else:
            cmd = [cc, f"-std={std}", "-Wall", "-Wextra", "-Werror", "-fno-builtin", "-nostdinc",
                   "-Iinclude", "-fsyntax-only", "-x", "c", "-"]
        p = subprocess.run(cmd, input=src, text=True, capture_output=True)
        if p.returncode == 0:
            raise SystemExit(f"negative compile check unexpectedly succeeded ({cc} {std}: {label})")

    predecl_nullptr = {cc: compiler_predeclares_nullptr_t(cc) for cc in compilers}
    jobs = [(cc, "c23", label, src) for cc in c23_compilers for label, src in c23_cases]
    jobs += [
        (cc, "c17", label, src)
        for cc in compilers
        for label, src in c17_cases
        if not (label == "c17 rejects nullptr_t" and predecl_nullptr[cc])
    ]
    with ThreadPoolExecutor(max_workers=4) as pool:
        for _ in pool.map(must_fail, jobs):
            pass
    return len(jobs)


def check_memset_explicit_retention(root, compilers):
    c23_compilers = [cc for cc in ("clang", "npkcee", "gcc") if cc in compilers and compiler_supports_c23(cc)]
    probe_src = (
        "#include <string.h>\n"
        "void wipe_explicit(int seed) {\n"
        "  unsigned char secret[64];\n"
        "  for (int i = 0; i < 64; i++) secret[i] = (unsigned char)(seed + i);\n"
        "  memset_explicit(secret, 0, sizeof secret);\n"
        "}\n"
        "void wipe_plain(int seed) {\n"
        "  unsigned char secret[64];\n"
        "  for (int i = 0; i < 64; i++) secret[i] = (unsigned char)(seed + i);\n"
        "  memset(secret, 0, sizeof secret);\n"
        "}\n"
    )
    with TemporaryDirectory(dir=root) as tmp:
        src = Path(tmp) / "retain.c"
        src.write_text(probe_src)
        for cc in c23_compilers:
            obj = Path(tmp) / f"retain-{cc}.o"
            # Hosted -O2 WITHOUT -ffreestanding and WITHOUT -fno-builtin!
            subprocess.run(
                [cc, "-std=c23", "-O2", "-fno-stack-protector", "-nostdinc", "-Iinclude",
                 "-c", str(src), "-o", str(obj)],
                check=True,
            )
            asm = subprocess.check_output(["objdump", "-dr", str(obj)], text=True)
            sections = {}
            cur = None
            for line in asm.splitlines():
                m = re.match(r"^[0-9a-f]+ <([^>]+)>:", line)
                if m:
                    cur = m.group(1)
                    sections[cur] = []
                elif cur is not None:
                    sections[cur].append(line)
            exp_body = "\n".join(sections.get("wipe_explicit", ()))
            plain_body = "\n".join(sections.get("wipe_plain", ()))
            if "memset_explicit" not in exp_body:
                raise SystemExit(f"memset_explicit call elided at -O2 ({cc})")
            if "memset" in plain_body:
                raise SystemExit(f"plain dead memset was not elided at -O2 ({cc}); retention control invalid")

    # Verify the compiled library routine in bytes.o retains byte-store instructions.
    bytes_obj = root / "bytes.o"
    if bytes_obj.is_file():
        lib_asm = subprocess.check_output(["objdump", "-dr", str(bytes_obj)], text=True)
        in_fn = False
        body = []
        for line in lib_asm.splitlines():
            if "<memset_explicit>:" in line:
                in_fn = True
            elif in_fn and re.match(r"^[0-9a-f]+ <", line):
                break
            elif in_fn:
                body.append(line)
        fn_text = "\n".join(body)
        if not re.search(r"\b(movdqu|movd|mov)\b.*\(%(rdi|r8|r9|rax)\)", fn_text):
            raise SystemExit(f"memset_explicit in {bytes_obj} lacks memory store instructions")


def conformance(root, suite=False):
    level = "O2" if suite else root.name
    targets = [("npklibc", "npkcee")] if suite else [("npklibc", "gcc"), ("npklibc", "clang")]
    callers = targets if suite else [("glibc", "gcc"), ("musl", "gcc")] + targets
    ran = 0
    for lib, cc in callers:
        out = root / f"c17_conformance-{lib}-{cc}"
        flags = ["-frounding-math"] + (["-DCHECK_NPK"] if lib == "npklibc" else ["-pthread"])
        if lib == "musl":
            # The musl sysroot leaves stdatomic.h to the compiler.
            flags += ["-idirafter", compiler_include_dir(cc)]
        compile_c("tests/c17_conformance.c", out, lib, level, cc=cc, flags=flags)
        p = subprocess.run([out.absolute()], capture_output=True, timeout=20)
        if p.returncode or p.stderr or p.stdout != b"c17 conformance ok\n":
            raise SystemExit(f"{out} failed ({p.returncode}, {p.stdout!r}, {p.stderr[:160]!r})")
        ran += 1
        if lib != "npklibc" or level != "O2":
            continue
        ld = {"gcc": "ld.lld", "clang": "ld.bfd", "npkcee": "npkld"}[cc]
        for mode in ("pie", "shared"):
            exe = root / f"c17_conformance-{cc}-{mode}"
            obj = exe.with_suffix(".o")
            mflags = ["-fPIE"] if mode == "pie" else ["-fPIC", "-ftls-model=initial-exec"]
            subprocess.run(
                [cc, "-std=c17", *LOCAL, "-fno-builtin", "-frounding-math", "-DCHECK_NPK", "-O2",
                 *mflags, "-c", "tests/c17_conformance.c", "-o", obj],
                check=True,
            )
            if mode == "pie":
                link(root, obj, exe, ld, flags=PACK)
            else:
                program(root, ld, exe, obj, search=str(root.absolute()))
            p = subprocess.run([exe.absolute()], capture_output=True, timeout=20)
            if p.returncode or p.stderr or p.stdout != b"c17 conformance ok\n":
                raise SystemExit(f"{exe} failed ({p.returncode}, {p.stdout!r}, {p.stderr[:160]!r})")
            ran += 1
    print(f"{root} c17 conformance passed ({ran} runs)", flush=True)

    # Package 803: C23 conformance (pinned Clang first so GCC 13 vs GCC 15 never changes diagnostics).
    c23_ccs = ["npkcee"] if suite else [c for c in ("clang", "gcc") if compiler_supports_c23(c)]
    c23_ran = 0
    traps = ("trap-size-small", "trap-size-large", "trap-align-bad", "trap-align-mismatch", "trap-align-size")
    for cc in c23_ccs:
        out = root / f"c23_conformance-{cc}"
        flags = ["-DCHECK_NPK"] + ([] if cc == "npkcee" else ["-frounding-math"])
        compile_c("tests/c23_conformance.c", out, "npklibc", level, cc=cc, standard="c23", flags=flags)
        p = subprocess.run([out.absolute()], capture_output=True, timeout=20)
        if p.returncode or p.stderr or p.stdout != b"c23 conformance ok\n":
            raise SystemExit(f"{out} failed ({p.returncode}, {p.stdout!r}, {p.stderr[:160]!r})")
        for mode in traps:
            tp = subprocess.run([out.absolute(), mode], capture_output=True, timeout=10)
            if tp.returncode != 125 or tp.stdout or tp.stderr:
                raise SystemExit(f"{out} {mode} expected trap 125, got ({tp.returncode}, {tp.stdout!r}, {tp.stderr!r})")
        c23_ran += 1
        if level != "O2":
            continue
        ld = {"gcc": "ld.lld", "clang": "ld.bfd", "npkcee": "npkld"}[cc]
        for mode in ("pie", "shared"):
            exe = root / f"c23_conformance-{cc}-{mode}"
            obj = exe.with_suffix(".o")
            mflags = ["-fPIE"] if mode == "pie" else ["-fPIC", "-ftls-model=initial-exec"]
            extra = [] if cc == "npkcee" else ["-frounding-math"]
            subprocess.run(
                [cc, "-std=c23", *LOCAL, "-fno-builtin", *extra, "-DCHECK_NPK", "-O2",
                 *mflags, "-c", "tests/c23_conformance.c", "-o", obj],
                check=True,
            )
            if mode == "pie":
                link(root, obj, exe, ld, flags=PACK)
            else:
                program(root, ld, exe, obj, search=str(root.absolute()))
            p = subprocess.run([exe.absolute()], capture_output=True, timeout=20)
            if p.returncode or p.stderr or p.stdout != b"c23 conformance ok\n":
                raise SystemExit(f"{exe} failed ({p.returncode}, {p.stdout!r}, {p.stderr[:160]!r})")
            c23_ran += 1
    if level == "O2":
        check_memset_explicit_retention(root, ("npkcee",) if suite else ("clang", "gcc"))
    print(f"{root} c23 conformance passed ({c23_ran} runs)", flush=True)

    # Package 804: POSIX option groups, LFS64 aliases and GNU/BSD additions.
    p804_ccs = ["npkcee"] if suite else ["gcc", "clang"]
    p804_ran = 0
    for cc in p804_ccs:
        out = root / f"posix_options-{cc}"
        compile_c("tests/posix_options.c", out, "npklibc", level, cc=cc)
        with TemporaryDirectory(dir=root) as tmp:
            p = subprocess.run([out.absolute()], capture_output=True, timeout=30,
                               env={"PATH": "/usr/bin:/bin", "TMPDIR": tmp, "LC_ALL": "C"})
        if p.returncode or p.stderr or p.stdout != b"posix options ok\n":
            raise SystemExit(f"{out} failed ({p.returncode}, {p.stdout!r}, {p.stderr[:240]!r})")
        p804_ran += 1
        if level != "O2":
            continue
        ld = {"gcc": "ld.lld", "clang": "ld.bfd", "npkcee": "npkld"}[cc]
        for mode in ("pie", "shared"):
            exe = root / f"posix_options-{cc}-{mode}"
            obj = exe.with_suffix(".o")
            mflags = ["-fPIE"] if mode == "pie" else ["-fPIC", "-ftls-model=initial-exec"]
            subprocess.run(
                [cc, "-std=c17", *LOCAL, "-fno-builtin", "-O2",
                 *mflags, "-c", "tests/posix_options.c", "-o", obj],
                check=True,
            )
            if mode == "pie":
                link(root, obj, exe, ld, flags=PACK)
            else:
                program(root, ld, exe, obj, search=str(root.absolute()))
            with TemporaryDirectory(dir=root) as tmp:
                p = subprocess.run([exe.absolute()], capture_output=True, timeout=30,
                                   env={"PATH": "/usr/bin:/bin", "TMPDIR": tmp, "LC_ALL": "C"})
            if p.returncode or p.stderr or p.stdout != b"posix options ok\n":
                raise SystemExit(f"{exe} failed ({p.returncode}, {p.stdout!r}, {p.stderr[:240]!r})")
            p804_ran += 1
    print(f"{root} posix options conformance passed ({p804_ran} runs)", flush=True)


def exercise(root, suite=False):
    data = inventory.load_inventory()
    stats = inventory.verify(data, check_doc=True)
    compilers = ("npkcee",) if suite else ("gcc", "clang")
    hdr_count, stand_jobs = check_standalone_and_wundef(compilers)
    check_header_order(data, compilers)
    if not suite:
        check_c17_macro_hygiene(data)
    check_compiler_headers(data, compilers)
    pos_jobs = check_positive_declarations(data, compilers)
    neg_jobs = check_negative_isolation(data, compilers)
    c23_neg = check_c23_negative_compile(compilers)
    conformance(root, suite=suite)
    print(
        f"{root} profiles ({'/'.join(compilers)}): {stats['headers']} headers "
        f"({stats['headers_present']} present/{stats['headers_unsupported']} unsupported), "
        f"{stats['tested']} tested/{stats['unsupported']} unsupported/{stats['open']} open decls, "
        f"{stand_jobs} standalone/-Wundef, {pos_jobs} positive, {neg_jobs} negative isolation, "
        f"{c23_neg} C23 negative-compile checks passed",
        flush=True,
    )


if __name__ == "__main__":
    exercise(Path("build/O2"), suite="--suite" in sys.argv)

"""Package 807: cross-target ABI layout probes, split-stack checks, binary-compat diff and feasibility record validation."""
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory

from cc import compile_c

ROOT = Path(__file__).resolve().parent.parent

# Expected Clang 20 freestanding ABI layout tuples:
# (ptr, long, ldbl_size, ldbl_mant, ldbl_align, va_list_size, va_list_align, ll_align, char_unsigned, ll_size)
EXPECTED_SCALARS = {
    "x86_64-unknown-linux-gnu":    (8, 8, 16,  64, 16, 24, 8, 8, 0, 8),
    "i386-unknown-linux-gnu":      (4, 4, 12,  64,  4,  4, 4, 4, 0, 8),
    "x86_64-unknown-linux-gnux32": (4, 4, 16,  64, 16, 16, 4, 8, 0, 8),
    "aarch64-unknown-linux-gnu":   (8, 8, 16, 113, 16, 32, 8, 8, 1, 8),
    "riscv64-unknown-linux-gnu":   (8, 8, 16, 113, 16,  8, 8, 8, 1, 8),
}

# Expected layout of current x86-64/LP64 npklibc headers when compiled across all 5 targets:
# (int64_t, intptr_t, size_t, time_t, struct_stat, jmp_buf, hdr_char_signed, real_char_signed)
EXPECTED_HEADERS = {
    "x86_64-unknown-linux-gnu":    (8, 8, 8, 8, 144, 88, 1, 1),
    "i386-unknown-linux-gnu":      (4, 4, 4, 4,  80, 44, 1, 1),
    "x86_64-unknown-linux-gnux32": (4, 4, 4, 4,  80, 44, 1, 1),
    "aarch64-unknown-linux-gnu":   (8, 8, 8, 8, 144, 88, 0, 0),
    "riscv64-unknown-linux-gnu":   (8, 8, 8, 8, 144, 88, 0, 0),
}

# Expected LLVM 20 "split-stack" codegen contract across targets:
# triple -> (emits_morestack, expected_tls_limit_operand_or_None)
EXPECTED_SPLIT_STACK = {
    "x86_64-unknown-linux-gnu":    (True, "%fs:112"),
    "i386-unknown-linux-gnu":      (True, "%gs:48"),
    "x86_64-unknown-linux-gnux32": (True, "%fs:64"),
    "aarch64-unknown-linux-gnu":   (False, None),
    "riscv64-unknown-linux-gnu":   (False, None),
}

# 12 core POSIX/C public types whose size/alignment differs from BOTH glibc and musl on x86-64.
EXPECTED_BINCOMPAT_DIFFS = {
    "pthread_cond_t", "pthread_rwlock_t", "pthread_barrier_t", "pthread_attr_t",
    "sem_t", "jmp_buf", "sigjmp_buf", "sigset_t", "struct sigaction",
    "struct termios", "regex_t", "struct aiocb",
}

EXPECTED_BINCOMPAT_MATCHES = {
    "pthread_mutex_t", "pthread_mutexattr_t", "pthread_condattr_t",
    "struct stat", "struct statvfs", "struct dirent", "fpos_t",
    "mbstate_t", "fenv_t", "glob_t", "wordexp_t", "struct mq_attr",
    "struct addrinfo", "struct msghdr", "struct timespec", "struct tm",
    "struct lconv", "div_t",
}

LEGACY_X86_SYSCALLS = {
    2, 4, 5, 6, 7, 21, 22, 23, 33, 34, 37, 57, 58, 82, 83, 84, 85,
    86, 87, 88, 89, 90, 92, 94, 132, 133, 158, 201, 213, 232, 235,
}

TIME64_SYSCALLS = {
    4, 5, 6, 23, 35, 38, 61, 96, 98, 128, 132, 201, 202, 220, 223, 224,
    227, 228, 229, 230, 235, 242, 243, 247, 262, 270, 271, 280, 286, 299,
}

REQUIRED_DOC_SECTIONS = (
    "## Executive summary",
    "## Toolchain readiness matrix",
    "## Runnable cross-ABI layout probes",
    "## Target evaluations",
    "### 1. i386 (ILP32, Linux 32-bit x86)",
    "### 2. time64 (Y2038-safe 64-bit time_t on 32-bit targets)",
    "### 3. x32 (x86_64-linux-gnux32)",
    "### 4. aarch64 (LP64 ARM64 Linux)",
    "### 5. riscv64 (LP64 RISC-V Linux)",
    "## Binary compatibility evaluation",
    "### glibc binary compatibility (libc.so.6)",
    "### musl binary compatibility (ld-musl-x86_64.so.1)",
    "## Codebase coupling and maintenance cost",
)


def check(cond, msg):
    if not cond:
        raise SystemExit(f"abi_feasibility FAIL: {msg}")


def extract_i32_array(ir_text, symbol, count):
    m = re.search(rf"@{symbol} = .*?constant \[{count} x i32\] \[([^\]]+)\]", ir_text)
    check(m is not None, f"missing @{symbol} [{count} x i32] in LLVM IR")
    return tuple(int(tok.strip().split()[-1]) for tok in m.group(1).split(","))


def probe_cross_targets():
    probe_c = ROOT / "tests/abi_probes.c"
    for triple, expect in EXPECTED_SCALARS.items():
        ir = subprocess.check_output(
            ["clang", f"--target={triple}", "-std=c17", "-O0", "-ffreestanding", "-nostdinc",
             "-DPROBE_SCALARS", "-S", "-emit-llvm", str(probe_c), "-o", "-"],
            text=True, timeout=30,
        )
        got = extract_i32_array(ir, "abi_scalars", 10)
        check(got == expect, f"scalar ABI mismatch for {triple}: got {got}, expected {expect}")

    for triple, expect in EXPECTED_HEADERS.items():
        ir = subprocess.check_output(
            ["clang", f"--target={triple}", "-std=c17", "-O0", "-ffreestanding", "-nostdinc",
             f"-I{ROOT / 'include'}", "-DPROBE_HEADERS", "-S", "-emit-llvm", str(probe_c), "-o", "-"],
            text=True, timeout=30,
        )
        got = extract_i32_array(ir, "abi_headers", 8)
        check(got == expect, f"header coupling mismatch for {triple}: got {got}, expected {expect}")


def probe_split_stack():
    sample_ir = (
        'define i32 @f(i32 %x) #0 {\n'
        '  %a = alloca [1024 x i8]\n'
        '  store volatile i8 1, ptr %a\n'
        '  ret i32 %x\n'
        '}\n'
        'attributes #0 = { "split-stack" }\n'
    )
    for triple, (expect_more, expect_reg) in EXPECTED_SPLIT_STACK.items():
        asm = subprocess.check_output(
            ["llc", f"-mtriple={triple}", "-filetype=asm", "-o", "-"],
            input=sample_ir, text=True, timeout=30,
        )
        has_more = "__morestack" in asm
        check(has_more == expect_more,
              f"LLVM split-stack mismatch for {triple}: has_more={has_more}, expected={expect_more}")
        if expect_reg is not None:
            check(expect_reg in asm,
                  f"LLVM split-stack limit operand {expect_reg!r} missing for {triple}")


def probe_npkc_target_lock():
    p = subprocess.run([str(ROOT / ".tools/npk/npkc"), "--target=i386-unknown-linux-gnu"],
                       capture_output=True, text=True, timeout=15)
    check(p.returncode != 0 and "unknown argument" in (p.stderr + p.stdout),
          f"expected npkc to reject --target, got rc={p.returncode}")
    bytes_ll = ROOT / "build/O2/bytes.ll"
    if bytes_ll.is_file():
        head = "\n".join(bytes_ll.read_text().splitlines()[:5])
        check('target triple = "x86_64-unknown-linux-gnu"' in head,
              f"unexpected npkc target triple in {bytes_ll}")


def probe_binary_compatibility(root):
    level = "O2" if root.name == "suite" else root.name
    src = ROOT / "tests/bincompat_probe.c"
    results = {}
    with TemporaryDirectory(prefix="npklibc-bc-") as td_str:
        td = Path(td_str)
        for lib in ("npklibc", "glibc", "musl"):
            exe = td / f"bc-{lib}"
            flags = ["-pthread"] if lib != "npklibc" else []
            compile_c(str(src), exe, lib, level, flags=flags)
            out = subprocess.check_output([str(exe)], text=True, timeout=20)
            results[lib] = {}
            for line in out.splitlines():
                tname, sz, al = line.rsplit(None, 2)
                results[lib][tname] = (int(sz), int(al))

        all_types = set(results["npklibc"])
        check(all_types == EXPECTED_BINCOMPAT_MATCHES | EXPECTED_BINCOMPAT_DIFFS,
              f"bincompat type set drifted: {sorted(all_types)}")

        actual_diffs_g = {k for k in all_types if results["npklibc"][k] != results["glibc"][k]}
        actual_diffs_m = {k for k in all_types if results["npklibc"][k] != results["musl"][k]}
        check(actual_diffs_g == EXPECTED_BINCOMPAT_DIFFS,
              f"glibc struct diffs changed: got {sorted(actual_diffs_g)}, expected {sorted(EXPECTED_BINCOMPAT_DIFFS)}")
        check(actual_diffs_m == EXPECTED_BINCOMPAT_DIFFS,
              f"musl struct diffs changed: got {sorted(actual_diffs_m)}, expected {sorted(EXPECTED_BINCOMPAT_DIFFS)}")

        # Dynamic ELF ABI check: minimal glibc program imports versioned glibc-private hooks.
        dyn_exe = td / "shout-glibc-dyn"
        subprocess.run(["gcc", "-O2", str(ROOT / "examples/shout.c"), "-o", str(dyn_exe)], check=True)
        undef = subprocess.check_output(["nm", "-Du", str(dyn_exe)], text=True)
        interp = subprocess.check_output(["readelf", "-lW", str(dyn_exe)], text=True)
        check("__libc_start_main@GLIBC_" in undef, "expected glibc dynamic binary to import __libc_start_main@GLIBC_*")
        check("__ctype_toupper_loc@GLIBC_" in undef, "expected glibc dynamic binary to import __ctype_toupper_loc@GLIBC_*")
        check("ld-linux-x86-64.so.2" in interp, "expected glibc dynamic binary PT_INTERP ld-linux-x86-64.so.2")

    # Shared library symbol-versioning & IFUNC comparison
    glibc_so = Path("/lib/x86_64-linux-gnu/libc.so.6")
    check(glibc_so.exists(), f"missing host {glibc_so}")
    gsyms = subprocess.check_output(["readelf", "--dyn-syms", "-W", str(glibc_so)], text=True)
    g_ver = sum(1 for l in gsyms.splitlines() if len(l.split()) >= 8 and l.split()[0].endswith(":") and l.split()[6] != "UND" and "@" in l.split()[7])
    g_ifunc = sum(1 for l in gsyms.splitlines() if len(l.split()) >= 8 and l.split()[0].endswith(":") and l.split()[3] == "IFUNC")
    check(g_ver >= 2000 and g_ifunc >= 20, f"unexpected glibc dynamic stats: versioned={g_ver}, ifuncs={g_ifunc}")

    npk_so = root / "libnpkc.so.1"
    check(npk_so.is_file(), f"missing {npk_so}")
    nsyms = subprocess.check_output(["readelf", "--dyn-syms", "-W", str(npk_so)], text=True)
    n_ver = sum(1 for l in nsyms.splitlines() if len(l.split()) >= 8 and l.split()[0].endswith(":") and l.split()[6] != "UND" and "@" in l.split()[7])
    n_ifunc = sum(1 for l in nsyms.splitlines() if len(l.split()) >= 8 and l.split()[0].endswith(":") and l.split()[3] == "IFUNC")
    check(n_ver == 0 and n_ifunc == 0, f"unexpected npklibc dynamic versioning/IFUNC: ver={n_ver}, ifunc={n_ifunc}")

    musl_so = ROOT / "build/musl/usr/lib/x86_64-linux-musl/libc.so"
    if musl_so.is_file():
        msyms = subprocess.check_output(["readelf", "--dyn-syms", "-W", str(musl_so)], text=True)
        m_ver = sum(1 for l in msyms.splitlines() if len(l.split()) >= 8 and l.split()[0].endswith(":") and l.split()[6] != "UND" and "@" in l.split()[7])
        check(m_ver == 0, f"unexpected musl versioned symbols: {m_ver}")


def audit_codebase_coupling_and_doc():
    sys_sites = 0
    sys_files = 0
    found_nums = set()
    for p in sorted((ROOT / "src").glob("*.npk")):
        txt = p.read_text()
        ms = list(re.finditer(r"\bsys\s*\(([^,\n)]+)", txt))
        if ms:
            sys_files += 1
            sys_sites += len(ms)
            for m in ms:
                nums = re.findall(r"(\d+)i64", m.group(1))
                if nums:
                    v = int(nums[-1])
                    if v >= 4096:
                        v -= 4096
                    found_nums.add(v)
    legacy_used = found_nums & LEGACY_X86_SYSCALLS
    time64_used = found_nums & TIME64_SYSCALLS
    check(sys_sites >= 500 and sys_files >= 40,
          f"unexpected syscall site count: {sys_sites} across {sys_files} files")
    check(len(legacy_used) >= 20, f"expected >=20 legacy x86-64 syscalls, found {len(legacy_used)}")
    check(len(time64_used) >= 20, f"expected >=20 time64-affected syscalls, found {len(time64_used)}")

    doc = ROOT / "docs/feasibility.md"
    check(doc.is_file(), "missing docs/feasibility.md")
    text = doc.read_text()
    for heading in REQUIRED_DOC_SECTIONS:
        check(heading in text, f"docs/feasibility.md missing required section {heading!r}")
    for token in ("Verdict", "Tool gaps", "Layout probes", "Maintenance cost", "Revisit criteria",
                  "%fs:112", "%gs:48", "%fs:64", "binary128", "NPKLD-CLI-003", "NPKLD-ELF-002",
                  "__libc_start_main", "time64", "asm-generic"):
        check(token in text, f"docs/feasibility.md missing required evidence token {token!r}")


def probe_sister_tools():
    with TemporaryDirectory(prefix="npklibc-sister-abi-") as td_str:
        td = Path(td_str)
        src_c = td / "t.c"
        src_c.write_text("int f(int x) { return x + 1; }\n")
        ll32 = td / "t32.ll"
        subprocess.run(["npkcee", "-m32", "-S", "-emit-llvm", str(src_c), "-o", str(ll32)], check=True)
        check('target triple = "i386-unknown-linux-gnu"' in ll32.read_text(),
              "npkcee -m32 did not emit i386-unknown-linux-gnu triple")

        src_asm = td / "t.asm"
        src_asm.write_text("bits 32\nglobal _start\n_start:\n  mov eax, 1\n  int 0x80\n")
        obj32 = td / "t32.o"
        subprocess.run(["npkasm", "-f", "elf32", str(src_asm), "-o", str(obj32)], check=True)
        hdr32 = subprocess.check_output(["readelf", "-hW", str(obj32)], text=True)
        check("ELF32" in hdr32 and "Intel 80386" in hdr32, f"npkasm -f elf32 unexpected header: {hdr32}")

        ar32 = td / "libt32.a"
        subprocess.run(["npkar", "rcsD", str(ar32), str(obj32)], check=True)
        check(ar32.is_file() and ar32.stat().st_size > 0, "npkar failed to archive ELF32 object")

        p_cli = subprocess.run(["npkld", "-m", "elf_i386", "-o", str(td / "out"), str(obj32)],
                               capture_output=True, text=True)
        check(p_cli.returncode != 0 and "NPKLD-CLI-003" in (p_cli.stderr + p_cli.stdout),
              f"npkld -m elf_i386 did not emit NPKLD-CLI-003: {p_cli.stderr!r}")

        p_elf = subprocess.run(["npkld", "-o", str(td / "out"), str(obj32)],
                               capture_output=True, text=True)
        check(p_elf.returncode != 0 and "NPKLD-ELF-002" in (p_elf.stderr + p_elf.stdout),
              f"npkld on ELF32 did not emit NPKLD-ELF-002: {p_elf.stderr!r}")

        bin32 = td / "bin32"
        subprocess.run(["ld.lld", "-m", "elf_i386", "-static", "-o", str(bin32), str(obj32)], check=True)
        p_dbg = subprocess.run(["npkdebug", "--batch", str(bin32)], capture_output=True, text=True)
        check("it's a program of 32 bits, and npkdebug debugs those of 64" in (p_dbg.stderr + p_dbg.stdout),
              f"npkdebug did not reject ELF32 binary: {p_dbg.stdout!r} {p_dbg.stderr!r}")


def exercise(root, suite=False):
    probe_cross_targets()
    probe_split_stack()
    probe_npkc_target_lock()
    probe_binary_compatibility(root)
    audit_codebase_coupling_and_doc()
    if suite:
        probe_sister_tools()
    tag = "suite (with 6-tool sister probe)" if suite else root.name
    print(f"{root} ABI feasibility probes ({tag}): 5 targets, split-stack, 30-type bincompat diff and feasibility record verified")

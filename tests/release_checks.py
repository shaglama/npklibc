"""Package 806: versioned sysroot, pkg-config, toolchain wrappers and reproducible release checks."""
import hashlib
import os
from pathlib import Path
import re
import shlex
import shutil
import signal
import subprocess
import tarfile
from tempfile import TemporaryDirectory, TemporaryFile

ROOT = Path(__file__).resolve().parent.parent
ARTIFACTS = ("crt1.o", "libc.a", "rcrt1.o", "libc-pie.a", "dcrt1.o", "ld-npk.so.1", "libnpkc.so.1")
STUBS = ("libm.a", "libpthread.a", "libdl.a", "librt.a")
TARGET = "x86_64-linux-npk"
ABI = "1"
FIXED_EPOCH = "1704067200"
LIMIT = 64 << 20


def check(cond, msg):
    if not cond:
        raise SystemExit(f"release_checks FAIL: {msg}")


def run_cmd(cmd, *, cwd=None, env=None, input_bytes=b"", expect_rc=0):
    """Run a command with limited time and output: a broken wrapper can print gigabytes."""
    cmd = ["prlimit", f"--fsize={LIMIT}", *(str(c) for c in cmd)]
    with TemporaryFile() as data, TemporaryFile() as out, TemporaryFile() as err:
        data.write(input_bytes)
        data.seek(0)
        p = subprocess.Popen(cmd, cwd=cwd, env=env, stdin=data, stdout=out, stderr=err, start_new_session=True)
        try:
            p.wait(timeout=60)
        except subprocess.TimeoutExpired:
            os.killpg(p.pid, signal.SIGKILL)
            p.wait()
            raise SystemExit(f"release_checks FAIL: command {cmd!r} timed out")
        for stream in (out, err):
            stream.seek(0)
        p = subprocess.CompletedProcess(cmd, p.returncode, out.read(1 << 20), err.read(1 << 20))
    if expect_rc is not None and p.returncode != expect_rc:
        raise SystemExit(
            f"release_checks FAIL: command {cmd!r} exited {p.returncode} (expected {expect_rc})\n"
            f"stdout: {p.stdout.decode(errors='replace')[:400]}\n"
            f"stderr: {p.stderr.decode(errors='replace')[:400]}"
        )
    return p


def sha256_file(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def verify_unsafe_prefixes():
    for bad in ("/", "/usr", "/usr/local", "/lib", "/lib64", "/usr/../usr", "relative/prefix"):
        p = run_cmd(["scripts/install.sh", f"--prefix={bad}", "--no-build"], cwd=ROOT, expect_rc=None)
        check(p.returncode != 0, f"install.sh accepted unsafe prefix {bad!r}")
        err = p.stderr.decode(errors="replace")
        check("unsafe system prefix" in err or "must be an absolute path" in err,
              f"install.sh unexpected error for {bad!r}: {err!r}")
    p = run_cmd(["scripts/uninstall.sh", "--prefix=/usr"], cwd=ROOT, expect_rc=None)
    check(p.returncode != 0 and "unsafe system prefix" in p.stderr.decode(errors="replace"),
          f"uninstall.sh accepted unsafe prefix /usr: {p.stderr!r}")
    p = run_cmd(["scripts/install.sh", "--prefix=/tmp/npk-badver", "--version=bad", "--no-build"],
                cwd=ROOT, expect_rc=None)
    check(p.returncode != 0 and "invalid version" in p.stderr.decode(errors="replace"),
          f"install.sh accepted invalid version: {p.stderr!r}")


def inspect_elf_modes(static_exe, pie_exe, shared_exe, executable_fn, expected_interp):
    # Fixed static: no INTERP, no DYNAMIC, no RWE, no unresolved symbols.
    executable_fn(static_exe)
    hdr = run_cmd(["readelf", "-hW", static_exe]).stdout.decode()
    check("EXEC" in hdr, f"{static_exe} is not ET_EXEC")

    # Static PIE: ET_DYN, no INTERP, RELRO, RELR, no NEEDED, no undefs.
    hdr = run_cmd(["readelf", "-hW", pie_exe]).stdout.decode()
    ph = run_cmd(["readelf", "-lW", pie_exe]).stdout.decode()
    dyn = run_cmd(["readelf", "-dW", pie_exe]).stdout.decode()
    undef = run_cmd(["nm", "-u", pie_exe]).stdout.decode().strip()
    check("DYN" in hdr and "INTERP" not in ph and "GNU_RELRO" in ph, f"{pie_exe} invalid PIE headers")
    check("(NEEDED)" not in dyn and "(RELR)" in dyn and not undef, f"{pie_exe} invalid PIE dynamic tags")

    # Shared: PT_INTERP points to our installed ld-npk.so.1, DT_NEEDED has libnpkc.so.1 and never host libc.
    ph = run_cmd(["readelf", "-lW", shared_exe]).stdout.decode()
    dyn = run_cmd(["readelf", "-dW", shared_exe]).stdout.decode()
    check(str(expected_interp) in ph, f"{shared_exe} PT_INTERP missing {expected_interp}")
    check("[libnpkc.so.1]" in dyn and "libc.so.6" not in dyn and "ld-linux" not in ph,
          f"{shared_exe} unexpected host libc dependency")


def verify_pkg_config(prefix, version):
    pc_bin = prefix / "bin/npk-pkg-config"
    pc_dir = prefix / "lib/pkgconfig"
    raw_env = os.environ.copy()
    raw_env["PKG_CONFIG_LIBDIR"] = str(pc_dir)
    raw_env["PKG_CONFIG_PATH"] = ""

    for name in ("npklibc", f"npklibc-{version}", "npklibc-pie", "npklibc-shared"):
        for runner, env in (([pc_bin], None), (["pkg-config"], raw_env)):
            run_cmd([*runner, "--exists", f"--exact-version={version}", name], env=env)
            modver = run_cmd([*runner, "--modversion", name], env=env).stdout.decode().strip()
            check(modver == version, f"{name} modversion {modver!r} != {version!r}")
            tgt = run_cmd([*runner, "--variable=target", name], env=env).stdout.decode().strip()
            abi = run_cmd([*runner, "--variable=abi", name], env=env).stdout.decode().strip()
            check(tgt == TARGET and abi == ABI, f"{name} bad target/abi ({tgt!r}/{abi!r})")
            cflags = run_cmd([*runner, "--cflags", name], env=env).stdout.decode().strip()
            libs = run_cmd([*runner, "--libs", name], env=env).stdout.decode().strip()
            for leaked in ("build/O0", "build/O2", "build/suite"):
                check(leaked not in cflags and leaked not in libs,
                      f"{name} leaked build path {leaked!r}: cflags={cflags!r} libs={libs!r}")
            check("-nostdinc" in cflags and "-nostdlib" in libs, f"{name} missing freestanding isolation flags")


def build_and_run_samples(prefix, version, executable_fn, suite, level):
    npk_cc = prefix / "bin/npk-cc"
    npk_cc_ver = prefix / f"bin/npk-cc-{version}"
    npk_cxx = prefix / "bin/npk-c++"
    npk_ld = prefix / "bin/npk-ld"
    npk_pc = prefix / "bin/npk-pkg-config"

    expected_sysroot = (prefix / f"sysroot/{TARGET}/{version}").resolve()
    check(run_cmd([npk_cc, "--print-sysroot"]).stdout.decode().strip() == str(expected_sysroot),
          "npk-cc --print-sysroot mismatch")
    check(run_cmd([npk_cc_ver, "--print-sysroot"]).stdout.decode().strip() == str(expected_sysroot),
          "versioned npk-cc --print-sysroot mismatch")
    check(f"npklibc {version}" in run_cmd([npk_cc, "--version"]).stdout.decode(),
          "npk-cc --version mismatch")

    compilers = [("npkcee", "npkld")] if suite else [("gcc", "lld"), ("clang", "bfd")]
    opt = "-O2" if suite else "-" + level

    with TemporaryDirectory(prefix="npklibc-samples-") as work_str:
        work = Path(work_str)

        # 1. Rebuild & run samples via npk-cc across all 3 link modes (working outside repo tree!)
        for cc, ld in compilers:
            s_bin = work / f"shout-{cc}-static"
            p_bin = work / f"shout-{cc}-pie"
            d_bin = work / f"shout-{cc}-shared"
            run_cmd([npk_cc, f"--cc={cc}", f"--ld={ld}", "--mode=static", "-std=c17", opt,
                     ROOT / "examples/shout.c", "-o", s_bin], cwd=work)
            run_cmd([npk_cc, f"--cc={cc}", f"--ld={ld}", "--mode=pie", "-std=c17", opt,
                     ROOT / "examples/shout.c", "-o", p_bin], cwd=work)
            run_cmd([npk_cc, f"--cc={cc}", f"--ld={ld}", "--mode=shared", "-std=c17", opt,
                     ROOT / "examples/shout.c", "-o", d_bin], cwd=work)

            inspect_elf_modes(s_bin, p_bin, d_bin, executable_fn,
                              expected_sysroot / f"usr/lib/ld-npk.so.{ABI}")
            for exe in (s_bin, p_bin, d_bin):
                out = run_cmd([exe, "hello", "sysroot"], cwd=work).stdout
                check(out == b"HELLO SYSROOT\n", f"{exe} output {out!r}")

            # Shared plugin (libprice.so) + shared receipt + dlopen quote
            sh_dir = work / f"shared-{cc}"
            sh_dir.mkdir()
            libprice = sh_dir / "libprice.so"
            run_cmd([npk_cc, f"--cc={cc}", f"--ld={ld}", "--mode=shared", "-shared", "-std=c17", opt,
                     "-Wl,-soname,libprice.so", ROOT / "examples/price.c", "-o", libprice], cwd=sh_dir)
            receipt = sh_dir / "receipt"
            run_cmd([npk_cc, f"--cc={cc}", f"--ld={ld}", "--mode=shared", "-std=c17", opt,
                     "-ftls-model=initial-exec", "-Wl,-rpath,$ORIGIN",
                     ROOT / "examples/receipt.c", libprice, "-o", receipt], cwd=sh_dir)
            check(run_cmd([receipt], cwd=sh_dir).stdout == b"5 items, $8.00\n", f"{receipt} mismatch")
            quote = sh_dir / "quote"
            run_cmd([npk_cc, f"--cc={cc}", f"--ld={ld}", "--mode=shared", "-std=c17", opt,
                     "-Wl,-rpath,$ORIGIN", ROOT / "examples/quote.c", "-ldl", "-o", quote], cwd=sh_dir)
            check(run_cmd([quote, "libprice.so"], cwd=sh_dir).stdout == b"notebook $3.25\n", f"{quote} mismatch")

            # Multi-threaded pcount (-pthread), math polar (-lm), neighbors, manifest, xxHash
            polar = work / f"polar-{cc}"
            run_cmd([npk_cc, f"--cc={cc}", f"--ld={ld}", "-std=c17", opt,
                     ROOT / "examples/polar.c", "-lm", "-o", polar], cwd=work)
            check(b"radius 5  angle 53.130102 degrees\n" == run_cmd([polar, "3", "4"], cwd=work).stdout,
                  f"{polar} mismatch")

            neighbors = work / f"neighbors-{cc}"
            run_cmd([npk_cc, f"--cc={cc}", f"--ld={ld}", "-std=c17", opt,
                     ROOT / "examples/neighbors.c", "-o", neighbors], cwd=work)
            nb_out = run_cmd([neighbors, "0.1"], cwd=work).stdout
            check(b"0x1.999999999999ap-4" in nb_out, f"{neighbors} mismatch: {nb_out!r}")

            pcount = work / f"pcount-{cc}"
            run_cmd([npk_cc, f"--cc={cc}", f"--ld={ld}", "-std=c17", opt, "-pthread",
                     ROOT / "examples/pcount.c", "-o", pcount], cwd=work)
            sample_txt = work / "sample.txt"
            sample_txt.write_bytes(b"hello sysroot\nline two\n")
            check(run_cmd([pcount, sample_txt], cwd=work).stdout == f"2 4 23 {sample_txt}\n".encode(),
                  f"{pcount} mismatch")

            # Operations that call the compiler's own support library.
            for mode in () if suite else ("static", "pie", "shared"):
                helpers = work / f"helpers-{cc}-{mode}"
                run_cmd([npk_cc, f"--cc={cc}", f"--ld={ld}", f"--mode={mode}", "-std=c17", opt,
                         ROOT / "tests/helpers.c", "-o", helpers], cwd=work)
                check(run_cmd([helpers], cwd=work).stdout == b"10c6f45449cb59c68de59 253116 5 5 0.1 0.7 3 16 0 7.59375 1.26765e+30 1 2\n",
                      f"{helpers} compiler support library")

            manifest_bin = work / f"manifest-{cc}"
            run_cmd([npk_cc, f"--cc={cc}", f"--ld={ld}", "-std=c17", opt,
                     ROOT / "examples/manifest.c", "-o", manifest_bin], cwd=work)
            mdir = work / f"mdir-{cc}"
            mdir.mkdir()
            (mdir / "alpha.txt").write_text("a")
            m_out = run_cmd([manifest_bin, "--flat", mdir], cwd=work).stdout.decode()
            check("alpha.txt" in m_out, f"{manifest_bin} mismatch: {m_out!r}")

            xxh_dir = ROOT / ".tools/programs"
            if (xxh_dir / "xxhash.h").is_file():
                xxh = work / f"xxh64-{cc}"
                run_cmd([npk_cc, f"--cc={cc}", f"--ld={ld}", "-std=c17", opt,
                         f"-I{xxh_dir}", ROOT / "examples/xxh64.c", "-o", xxh], cwd=work)
                check(run_cmd([xxh], cwd=work, input_bytes=b"abc").stdout == b"44bc2cf5ad770999\n",
                      f"{xxh} mismatch")

        # 2. Direct pkg-config driven builds (fixed static, static PIE, shared)
        pc_cc = "npkcee" if suite else "gcc"
        pc_ld_flag = ["--ld-path=npkld"] if suite else []
        for pc_name, src, args, expect in (
            ("npklibc", ROOT / "examples/polar.c", ["3", "4"], b"radius 5  angle 53.130102 degrees\n"),
            ("npklibc-pie", ROOT / "examples/relocate.c", [], b"value 2\n"),
            ("npklibc-shared", ROOT / "examples/shout.c", ["pkg", "config"], b"PKG CONFIG\n"),
        ):
            cflags = shlex.split(run_cmd([npk_pc, "--cflags", pc_name], cwd=work).stdout.decode())
            libs = shlex.split(run_cmd([npk_pc, "--libs", pc_name], cwd=work).stdout.decode())
            exe = work / f"pc-{pc_name}"
            run_cmd([pc_cc, *pc_ld_flag, "-std=c17", opt, *cflags, src, "-lm", *libs, "-o", exe], cwd=work)
            out = run_cmd([exe, *args], cwd=work).stdout
            check(expect in out, f"pkg-config {pc_name} output {out!r} missing {expect!r}")

        # 3. Direct npk-ld wrapper (compile object separately, link in all 3 modes)
        ld_tool = "npkld" if suite else "ld.lld"
        for mode in ("static", "pie", "shared"):
            obj = work / f"ldtest-{mode}.o"
            exe = work / f"ldtest-{mode}"
            run_cmd([npk_cc, f"--cc={pc_cc}", f"--mode={mode}", "-std=c17", opt,
                     "-c", ROOT / "examples/shout.c", "-o", obj], cwd=work)
            run_cmd([npk_ld, f"--ld={ld_tool}", f"--mode={mode}", "-o", exe, obj], cwd=work)
            check(run_cmd([exe, mode], cwd=work).stdout == f"{mode.upper()}\n".encode(),
                  f"npk-ld {mode} mismatch")

        # 4. Freestanding C++ via npk-c++ (GCC and Clang)
        if not suite:
            for cxx in ("g++", "clang++"):
                for mode in ("static", "pie"):
                    exe = work / f"tls-{cxx}-{mode}"
                    run_cmd([npk_cxx, f"--cxx={cxx}", f"--mode={mode}", "-std=c++17", opt,
                             ROOT / "examples/tls.cpp", "-o", exe], cwd=work)
                    check(run_cmd([exe], cwd=work).stdout == b"OK\n", f"{exe} C++ tls mismatch")
                for mode in ("static", "pie", "shared"):
                    exe = work / f"cxx-{cxx}-{mode}"
                    run_cmd([npk_cxx, f"--cxx={cxx}", f"--mode={mode}", "-std=c++17", opt,
                             ROOT / "tests/cxx.cpp", "-o", exe], cwd=work)
                    check(run_cmd([exe], cwd=work).stdout == b"C++ ok\n", f"{exe} C++ mismatch")

        # 5. C23 sample + --cc-includes SIMD intrinsic reconciliation + direct --sysroot pre-include
        c23_src = work / "c23_sample.c"
        c23_src.write_text(
            "#include <stdbit.h>\n#include <stdckdint.h>\n#include <string.h>\n#include <stdio.h>\n"
            "int main(void) {\n"
            "  int sum = 0; bool ov = ckd_add(&sum, 20, 22);\n"
            "  char sec[16]; memset_explicit(sec, 0x5a, sizeof sec);\n"
            "  printf(\"%u:%d:%d\\n\", stdc_count_ones(0x55u), sum, (int)ov);\n"
            "  return 0;\n"
            "}\n"
        )
        c23_cc = "npkcee" if suite else "clang"
        c23_ld = "npkld" if suite else "lld"
        c23_exe = work / "c23_sample"
        run_cmd([npk_cc, f"--cc={c23_cc}", f"--ld={c23_ld}", "-std=c23", opt, c23_src, "-o", c23_exe], cwd=work)
        check(run_cmd([c23_exe], cwd=work).stdout == b"4:42:0\n", "C23 sample mismatch")

        simd_src = work / "simd_probe.c"
        simd_src.write_text(
            "#include <float.h>\n#include <emmintrin.h>\n"
            "int main(void) { __m128i v = _mm_set1_epi32(FLT_ROUNDS); return _mm_cvtsi128_si32(v) != 1; }\n"
        )
        simd_exe = work / "simd_probe"
        run_cmd([npk_cc, f"--cc={c23_cc}", f"--ld={c23_ld}", "--cc-includes", "-std=c17", opt,
                 simd_src, "-o", simd_exe], cwd=work)
        run_cmd([simd_exe], cwd=work)

        # Direct --sysroot auto-preincludes <stdc-predef.h> on GCC and npkcee
        predef_src = work / "predef_probe.c"
        predef_src.write_text(
            "#if !defined(__STDC_IEC_559__) || !defined(__STDC_ISO_10646__)\n"
            "#error \"stdc-predef.h was not auto-included from sysroot\"\n"
            "#endif\nint predef_ok = 1;\n"
        )
        sys_cc = "npkcee" if suite else "gcc"
        run_cmd([sys_cc, "-std=c17", f"--sysroot={expected_sysroot}", "-fsyntax-only", predef_src], cwd=work)


def verify_tarball_reproducibility_and_relocation(root, version, executable_fn, suite):
    level = "O2" if suite else root.name
    bundle = f"npklibc-{version}-{TARGET}"
    with TemporaryDirectory(prefix="npklibc-repro-") as td_str:
        td = Path(td_str)
        out1 = td / "rel1"
        out2 = td / "rel2"

        # If test.sh kept the first clean build in first-*, verify two genuinely separate builds
        # staged into distinct directories produce bit-for-bit identical release tarballs!
        first_dir = root
        if (root / "first-libc.a").is_file():
            first_dir = td / "clean1"
            first_dir.mkdir()
            for art in ARTIFACTS:
                shutil.copy2(root / f"first-{art}", first_dir / art)

        run_cmd([
            "scripts/release.sh", f"--out={out1}", f"--build-dir={first_dir}",
            f"--level=-{level}", f"--version={version}", f"--source-date-epoch={FIXED_EPOCH}", "--no-build"
        ], cwd=ROOT)
        run_cmd([
            "scripts/release.sh", f"--out={out2}", f"--build-dir={root}",
            f"--level=-{level}", f"--version={version}", f"--source-date-epoch={FIXED_EPOCH}", "--no-build"
        ], cwd=ROOT)

        tb1 = out1 / f"{bundle}.tar.gz"
        tb2 = out2 / f"{bundle}.tar.gz"
        check(tb1.read_bytes() == tb2.read_bytes(), "two clean release tarballs differ")
        check((out1 / f"{bundle}.sha256").read_text() == (out2 / f"{bundle}.sha256").read_text(),
              "two clean release .sha256 files differ")
        check((out1 / f"{bundle}.metadata").read_text() == (out2 / f"{bundle}.metadata").read_text(),
              "two clean release .metadata files differ")
        run_cmd(["sha256sum", "--check", "--status", f"{bundle}.sha256"], cwd=out2)

        # Inspect tarball metadata: sorted members, uid/gid 0, fixed mtime, no unsafe paths, exact header count.
        expected_headers = sorted(str(p.relative_to(ROOT / "include")) for p in (ROOT / "include").rglob("*.h"))
        with tarfile.open(tb2, "r:gz") as tf:
            members = tf.getmembers()
            names = [m.name for m in members]
            check(names == sorted(names), "tarball entries are not sorted deterministically")
            for m in members:
                check(not m.name.startswith("/") and ".." not in Path(m.name).parts,
                      f"unsafe tarball member {m.name!r}")
                check(m.uid == 0 and m.gid == 0 and m.uname == "" and m.gname == "",
                      f"non-deterministic owner on {m.name!r}: {m.uid}:{m.gid} {m.uname}:{m.gname}")
                check(m.mtime == int(FIXED_EPOCH), f"non-deterministic mtime on {m.name!r}: {m.mtime}")
            hdr_prefix = f"{bundle}/sysroot/{TARGET}/{version}/usr/include/"
            packed_headers = sorted(n[len(hdr_prefix):] for n in names if n.startswith(hdr_prefix) and n.endswith(".h"))
            check(packed_headers == expected_headers,
                  f"tarball header count mismatch ({len(packed_headers)} vs {len(expected_headers)})")
            for art in ARTIFACTS + STUBS:
                check(f"{bundle}/sysroot/{TARGET}/{version}/usr/lib/{art}" in names, f"missing {art} in tarball")
            for pc in ("npklibc.pc", f"npklibc-{version}.pc", "npklibc-pie.pc", "npklibc-shared.pc"):
                check(f"{bundle}/lib/pkgconfig/{pc}" in names, f"missing {pc} in tarball")

        # Extract tarball into a fresh relocated directory and prove full relocatability!
        reloc_root = td / "relocated"
        reloc_root.mkdir()
        run_cmd(["tar", "-xzf", tb2, "-C", reloc_root])
        unpacked = reloc_root / bundle
        run_cmd(["sha256sum", "--check", "--status", f"share/npklibc/{version}/MANIFEST.sha256"], cwd=unpacked)
        verify_pkg_config(unpacked, version)
        build_and_run_samples(unpacked, version, executable_fn, suite, level)


def verify_install_multiversion_destdir_and_uninstall(root, version, executable_fn, suite):
    level = "O2" if suite else root.name
    with TemporaryDirectory(prefix="npklibc-inst-") as td_str:
        td = Path(td_str)

        # 1. Clean temporary prefix install, sentinel preservation, clean uninstall, empty prefix check
        pfx = td / "prefix"
        pfx.mkdir()
        sentinel = pfx / "keep-unrelated.txt"
        sentinel.write_text("do not delete\n")
        run_cmd([
            "scripts/install.sh", f"--prefix={pfx}", f"--build-dir={root}",
            f"--level=-{level}", f"--version={version}", "--no-build", "--verify"
        ], cwd=ROOT)
        verify_pkg_config(pfx, version)
        build_and_run_samples(pfx, version, executable_fn, suite, level)

        # Tamper detection: check manifest catches a modified file
        meta_file = pfx / f"share/npklibc/{version}/METADATA"
        orig_meta = meta_file.read_bytes()
        meta_file.write_bytes(orig_meta + b"#tampered\n")
        p_bad = run_cmd(["sha256sum", "--check", "--status", f"share/npklibc/{version}/MANIFEST.sha256"],
                        cwd=pfx, expect_rc=None)
        check(p_bad.returncode != 0, "MANIFEST.sha256 failed to detect modified file")
        meta_file.write_bytes(orig_meta)
        run_cmd(["sha256sum", "--check", "--status", f"share/npklibc/{version}/MANIFEST.sha256"], cwd=pfx)

        # Uninstall preserves unrelated sentinel and removes every npklibc file/dir
        run_cmd(["scripts/uninstall.sh", f"--prefix={pfx}", f"--version={version}"], cwd=ROOT)
        remaining = sorted(str(p.relative_to(pfx)) for p in pfx.rglob("*"))
        check(remaining == ["keep-unrelated.txt"] and sentinel.read_text() == "do not delete\n",
              f"unexpected remaining files after uninstall: {remaining}")

        # Second uninstall fails cleanly
        p_dup = run_cmd(["scripts/uninstall.sh", f"--prefix={pfx}", f"--version={version}"],
                        cwd=ROOT, expect_rc=None)
        check(p_dup.returncode != 0 and "no installed npklibc" in p_dup.stderr.decode(errors="replace"),
              f"repeat uninstall unexpected result: rc={p_dup.returncode} err={p_dup.stderr!r}")

        # 2. DESTDIR staged install + clean empty uninstall
        dest = td / "destdir"
        logical = "/opt/npklibc-staged"
        run_cmd([
            "scripts/install.sh", f"--prefix={logical}", f"--destdir={dest}",
            f"--build-dir={root}", f"--level=-{level}", f"--version={version}", "--no-build", "--verify"
        ], cwd=ROOT)
        staged = dest / logical.lstrip("/")
        check((staged / f"sysroot/{TARGET}/{version}/usr/lib/libc.a").is_file(), "DESTDIR install missing libc.a")
        run_cmd(["scripts/uninstall.sh", f"--prefix={logical}", f"--destdir={dest}", f"--version={version}"],
                cwd=ROOT)
        check(list(staged.rglob("*")) == [], f"DESTDIR uninstall left files: {list(staged.rglob('*'))}")

        # 3. Multi-version coexistence (0.7.9 + current version) and rollback on uninstall
        multi = td / "multi"
        old_ver = "0.7.9"
        run_cmd([
            "scripts/install.sh", f"--prefix={multi}", f"--build-dir={root}",
            f"--level=-{level}", f"--version={old_ver}", "--no-build", "--verify"
        ], cwd=ROOT)
        run_cmd([
            "scripts/install.sh", f"--prefix={multi}", f"--build-dir={root}",
            f"--level=-{level}", f"--version={version}", "--no-build", "--verify"
        ], cwd=ROOT)
        check(run_cmd([multi / f"bin/npk-cc-{old_ver}", "--print-sysroot"]).stdout.decode().strip().endswith(f"/{old_ver}"),
              "older versioned npk-cc wrapper did not stay pinned")
        check(run_cmd([multi / "bin/npk-cc", "--print-sysroot"]).stdout.decode().strip().endswith(f"/{version}"),
              "unversioned npk-cc did not follow current version")
        check(run_cmd([multi / "bin/npk-pkg-config", "--modversion", "npklibc"]).stdout.decode().strip() == version,
              "npklibc.pc did not reflect latest version")

        # Uninstall newer version -> current rolls back cleanly to old_ver and its manifest verifies!
        run_cmd(["scripts/uninstall.sh", f"--prefix={multi}", f"--version={version}"], cwd=ROOT)
        check(not (multi / f"sysroot/{TARGET}/{version}").exists(), "uninstalled newer sysroot still exists")
        check(run_cmd([multi / "bin/npk-cc", "--print-sysroot"]).stdout.decode().strip().endswith(f"/{old_ver}"),
              "current did not roll back to older version after uninstall")
        check(run_cmd([multi / "bin/npk-pkg-config", "--modversion", "npklibc"]).stdout.decode().strip() == old_ver,
              "npklibc.pc Version did not roll back to older version")
        run_cmd(["sha256sum", "--check", "--status", f"share/npklibc/{old_ver}/MANIFEST.sha256"], cwd=multi)

        # Uninstall remaining version -> prefix is 100% empty
        run_cmd(["scripts/uninstall.sh", f"--prefix={multi}", f"--version={old_ver}"], cwd=ROOT)
        check(list(multi.rglob("*")) == [], f"multi-version uninstall left files: {list(multi.rglob('*'))}")


def exercise(root, executable_fn, suite=False):
    version = (ROOT / "VERSION").read_text().strip()
    check(re.fullmatch(r"\d+\.\d+\.\d+", version), f"invalid VERSION {version!r}")
    verify_unsafe_prefixes()
    verify_install_multiversion_destdir_and_uninstall(root, version, executable_fn, suite)
    verify_tarball_reproducibility_and_relocation(root, version, executable_fn, suite)
    tag = "suite" if suite else root.name
    print(f"{root} release sysroot {version} ({tag}): reproducible tarball, pkg-config, samples, multi-version and clean uninstall passed")

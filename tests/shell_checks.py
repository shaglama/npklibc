"""POSIX shell and build utilities, upstream dash 0.5.12, and configure in a scratch sysroot."""
import os
from pathlib import Path
import shutil
import stat
import subprocess
from tempfile import TemporaryDirectory

from cc import LOCAL, MUSL, WARNINGS, compile_c
from loader_checks import program
from pie_checks import PACK, link

CASES = ("posix_strings", "posix_proc", "posix_fs")

DASH_SRCS = (
    "alias arith_yacc arith_yylex cd error eval exec expand histedit input jobs "
    "mail main memalloc miscbltin mystring options parser redir show trap output "
    "system var bltin/printf bltin/test bltin/times"
).split()
DASH_GENS = ("builtins", "init", "nodes", "signames", "syntax")

SHELL_SCRIPT = r"""set -eu
x=40
y=$((x + 2))
printf 'arith=%d\n' "$y"
val=""
printf 'param=%s:%s:%d:%s\n' "${val:-def}" "${x:+ok}" "${#y}" "${x#4}"
fn() {
    local a="$1"
    printf 'fn=%s\n' "$a"
}
fn "hello world"
printf 'a\nb\nc\n' | while read -r line; do
    printf 'line:%s\n' "$line"
done
cat <<'EOF'
heredoc $x $((1+1))
EOF
# Redirect, fd dup, subshell, pipeline status
(
    exec 3>&1
    out=$(printf 'sub\n' >&3)
)
# Glob and test builtins
touch f1.txt f2.txt .dot
n=0
for f in f*.txt; do
    test -f "$f" && n=$((n + 1))
done
printf 'glob=%d\n' "$n"
rm -f f1.txt f2.txt .dot
# getopts builtin
set -- -a -b val rest
res=""
while getopts "ab:" opt; do
    case "$opt" in
        a) res="${res}A" ;;
        b) res="${res}B:$OPTARG" ;;
    esac
done
shift $((OPTIND - 1))
printf 'getopts=%s|%s\n' "$res" "$1"
# Trap + background job + kill + wait
trap 'printf "trapped\n"' USR1
kill -USR1 $$
(exit 17) &
pid=$!
set +e
wait "$pid"
rc=$?
set -e
printf 'wait=%d\n' "$rc"
# umask, ulimit, cd/pwd, times
oldmask=$(umask)
umask 027
printf 'umask=%s\n' "$(umask)"
umask "$oldmask"
mkdir sub && (cd sub && pwd >/dev/null) && rmdir sub
t=$(times)
test -n "$t" && printf 'times=ok\n'
printf 'done=ok\n'
"""

CLASSIFIED_NO = {
    "checking for gawk... no",
    "checking whether we are cross compiling... no",
    "checking minix/config.h usability... no",
    "checking minix/config.h presence... no",
    "checking for minix/config.h... no",
    "checking for sigsetmask... no",
}

EXPECTED_HAVE = (
    "HAVE_ALLOCA_H", "HAVE_PATHS_H", "HAVE_BSEARCH", "HAVE_FACCESSAT",
    "HAVE_FNMATCH", "HAVE_GETPWNAM", "HAVE_GETRLIMIT", "HAVE_ISALPHA",
    "HAVE_KILLPG", "HAVE_MEMPCPY", "HAVE_STPCPY", "HAVE_STRCHRNUL",
    "HAVE_STRSIGNAL", "HAVE_STRTOD", "HAVE_STRTOIMAX", "HAVE_STRTOUMAX",
    "HAVE_SYSCONF", "HAVE_ST_MTIM",
)

EXPECTED_LFS64_YES = (
    "checking whether stat64 is declared... yes",
    "checking for stat64... yes",
    "checking for glob64... yes",
    "checking for open64... yes",
)

FORBIDDEN_LFS64_FALLBACKS = (
    "#define stat64 stat",
    "#define fstat64 fstat",
    "#define lstat64 lstat",
    "#define glob64 glob",
    "#define glob64_t glob_t",
    "#define globfree64 globfree",
    "#define open64 open",
    "#define readdir64 readdir",
    "#define dirent64 dirent",
)


def callers(root, suite, name, source):
    level = "O2" if suite else root.name
    for lib in ("glibc", "musl"):
        out = root / f"{name}-{lib}-gcc"
        compile_c(source, out, lib, level, flags=["-DMUSL"] if lib == "musl" else [])
        yield out
    ld = "npkld" if suite else "ld.lld"
    for cc in (["npkcee"] if suite else ["gcc", "clang"]):
        out = root / f"{name}-npklibc-{cc}"
        compile_c(source, out, "npklibc", level, cc=cc, flags=["-DNPK"])
        yield out
        obj = root / (out.name + "-pic.o")
        flags = ["-std=c17"] if suite else WARNINGS
        subprocess.run([cc, *flags, *LOCAL, "-fno-builtin", "-DNPK", "-" + level, "-fPIC",
                        "-c", source, "-o", obj], check=True)
        pie = root / (out.name + "-pie")
        link(root, obj, pie, ld, flags=PACK)
        yield pie
        shared = root / (out.name + "-shared")
        program(root, ld, shared, obj)
        yield shared


def write_sysroot(root, cc, linker, level, mode="static"):
    """Populate a scratch sysroot with npklibc headers, libs and a cc wrapper."""
    sysroot = (root / f"sysroot-{cc}-{mode}").absolute()
    if sysroot.exists():
        shutil.rmtree(sysroot)
    shutil.copytree("include", sysroot / "include")
    libdir = sysroot / "lib"
    libdir.mkdir(parents=True)
    for art in ("crt1.o", "libc.a", "rcrt1.o", "libc-pie.a", "dcrt1.o", "ld-npk.so.1", "libnpkc.so.1"):
        shutil.copy2(root / art, libdir / art)
    bindir = sysroot / "bin"
    bindir.mkdir()
    wrapper = bindir / "cc"
    if cc == "npkcee":
        script = f"""#!/usr/bin/env bash
set -euo pipefail
SYSROOT="{sysroot}"
compile_only=0
preprocess=0
out=""
objs=()
srcs=()
cflags=()
libs=()
while [[ $# -gt 0 ]]; do
    case "$1" in
        -c) compile_only=1; shift ;;
        -E) preprocess=1; shift ;;
        -o) out="$2"; shift 2 ;;
        -I*|-D*|-U*|-O*|-std=*|-include|-W*|-f*|-g*|-w)
            if [[ "$1" == "-include" || "$1" == "-I" ]]; then cflags+=("$1" "$2"); shift 2
            elif [[ "$1" == -fPIC || "$1" == -fPIE || "$1" == -g* ]]; then shift
            else cflags+=("$1"); shift; fi ;;
        -L*|-l*|-Wl,*|-static|-pthread)
            if [[ "$1" == -L* ]]; then shift
            elif [[ "$1" == -l* ]]; then libs+=("$1"); shift
            else shift; fi ;;
        *.c) srcs+=("$1"); shift ;;
        *.o|*.a) objs+=("$1"); shift ;;
        *) shift ;;
    esac
done
base=(-std=gnu17 -ffreestanding -fno-builtin -fno-stack-protector -nostdinc -I"$SYSROOT/include")
if [[ $preprocess == 1 ]]; then
    if [[ -n "$out" ]]; then
        exec npkcee "${{base[@]}}" "${{cflags[@]}}" -E "${{srcs[@]}}" -o "$out"
    else
        exec npkcee "${{base[@]}}" "${{cflags[@]}}" -E "${{srcs[@]}}"
    fi
elif [[ $compile_only == 1 ]]; then
    exec npkcee "${{base[@]}}" "${{cflags[@]}}" -c "${{srcs[@]}}" ${{out:+-o "$out"}}
else
    tmp=""
    if [[ ${{#srcs[@]}} -gt 0 ]]; then
        tmp=$(mktemp -d)
        trap 'rm -rf "$tmp"' EXIT
        i=0
        for s in "${{srcs[@]}}"; do
            o="$tmp/obj_$i.o"
            npkcee "${{base[@]}}" "${{cflags[@]}}" -c "$s" -o "$o"
            objs+=("$o")
            i=$((i + 1))
        done
    fi
    exec npkld -static --gc-sections -o "${{out:-a.out}}" "$SYSROOT/lib/crt1.o" "${{objs[@]}}" "$SYSROOT/lib/libc.a"
fi
"""
    else:
        fuse = linker.removeprefix("ld.")
        pic_flag = "-fPIC" if mode != "static" else ""
        if mode == "static":
            link_flags = f'-static -nostdlib -fuse-ld={fuse} -Wl,--gc-sections "$SYSROOT/lib/crt1.o" "${{args[@]}}" "$SYSROOT/lib/libc.a"'
        elif mode == "pie":
            link_flags = f'-static -pie -nostdlib -fuse-ld={fuse} -Wl,--no-dynamic-linker,-z,text,-z,now,-z,relro,-z,pack-relative-relocs,--gc-sections "$SYSROOT/lib/rcrt1.o" "${{args[@]}}" "$SYSROOT/lib/libc-pie.a"'
        else:
            link_flags = f'-pie -nostdlib -fuse-ld={fuse} -Wl,-z,text,-z,now,-z,relro,--allow-shlib-undefined,-dynamic-linker,"$SYSROOT/lib/ld-npk.so.1",-rpath,"$SYSROOT/lib" "$SYSROOT/lib/dcrt1.o" "${{args[@]}}" "$SYSROOT/lib/libnpkc.so.1"'
        script = f"""#!/usr/bin/env bash
set -euo pipefail
SYSROOT="{sysroot}"
compile_only=0
preprocess=0
args=()
for a in "$@"; do
    case "$a" in
        -c) compile_only=1 ;;
        -E) preprocess=1 ;;
    esac
    args+=("$a")
done
base=({cc} -std=gnu17 -{level} {pic_flag} -ffreestanding -fno-builtin -fno-stack-protector -nostdinc -I"$SYSROOT/include")
if [[ $preprocess == 1 || $compile_only == 1 ]]; then
    exec "${{base[@]}}" "${{args[@]}}"
else
    exec "${{base[@]}}" {link_flags}
fi
"""
    wrapper.write_text(script)
    wrapper.chmod(wrapper.stat().st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
    return sysroot, wrapper


def build_dash_host(root, lib, level, dash_src, env):
    """Configure and build upstream dash against static glibc or musl."""
    bdir = (root / f"dash-{lib}").absolute()
    if bdir.exists():
        shutil.rmtree(bdir)
    bdir.mkdir()
    if lib == "glibc":
        cc = bdir / "cc"
        cc.write_text(f"#!/usr/bin/env bash\nexec gcc -std=gnu17 -{level} -w \"$@\"\n")
        cc.chmod(0o755)
        extra = ["LDFLAGS=-static"]
    else:
        mlib = (MUSL / "lib/x86_64-linux-musl").absolute()
        minc = (MUSL / "include/x86_64-linux-musl").absolute()
        cc = bdir / "cc"
        cc.write_text(f"""#!/usr/bin/env bash
set -euo pipefail
compile_only=0; preprocess=0
for a in "$@"; do
    case "$a" in -c) compile_only=1 ;; -E) preprocess=1 ;; esac
done
base=(gcc -std=gnu17 -{level} -w -nostdinc -isystem "{minc}")
if [[ $preprocess == 1 || $compile_only == 1 ]]; then
    exec "${{base[@]}}" "$@"
else
    exec "${{base[@]}}" -static -nostdlib -no-pie "{mlib}/crt1.o" "{mlib}/crti.o" "$@" "{mlib}/libc.a" -lgcc "{mlib}/crtn.o"
fi
""")
        cc.chmod(0o755)
        extra = []
    subprocess.run([str(dash_src / "configure"), f"CC={cc}", *extra],
                   cwd=bdir, env=env, capture_output=True, text=True, check=True)
    subprocess.run(["make", "-j4"], cwd=bdir, env=env, capture_output=True, text=True, check=True)
    return bdir / "src/dash"


def build_dash_npk(root, cc, ld, level, builddir, mode="static"):
    """Build upstream dash against npklibc in fixed static, static PIE, or shared mode."""
    out = root / f"dash-npklibc-{cc}-{mode}"
    gen = builddir / "src"
    pic = ["-fPIC"] if mode != "static" else []
    objs = []
    base = [cc, "-std=gnu17", "-" + level, *LOCAL, "-fno-builtin", *pic,
            "-DBSD=1", "-DSHELL", "-include", str(builddir / "config.h"),
            "-I", str(gen), "-Ibuild/dash/src"]
    if cc != "npkcee":
        base.append("-w")
    for s in DASH_SRCS:
        o = root / f"dash-{cc}-{mode}-{Path(s).name}.o"
        subprocess.run([*base, "-c", f"build/dash/src/{s}.c", "-o", o], check=True)
        objs.append(o)
    for g in DASH_GENS:
        o = root / f"dash-{cc}-{mode}-gen-{g}.o"
        subprocess.run([*base, "-c", str(gen / f"{g}.c"), "-o", o], check=True)
        objs.append(o)
    if mode == "static":
        subprocess.run([ld, "-static", "--gc-sections", "-o", out,
                        root / "crt1.o", *objs, root / "libc.a"], check=True)
    elif mode == "pie":
        # Link all objects into a single static PIE executable
        subprocess.run([ld, "-static", "-pie", "--no-dynamic-linker", "-z", "text",
                        "-z", "now", "-z", "relro", *PACK, "--gc-sections",
                        "-o", out, root / "rcrt1.o", *objs, root / "libc-pie.a"], check=True)
    else:
        subprocess.run([ld, "-pie", "-z", "text", "-z", "now", "-z", "relro",
                        "--allow-shlib-undefined",
                        "-dynamic-linker", str((root / "ld-npk.so.1").absolute()),
                        "-rpath", str(root.absolute()), "-o", out,
                        root / "dcrt1.o", *objs, root / "libnpkc.so.1"], check=True)
    return out


def run_shell_corpus(dash_path, workroot):
    with TemporaryDirectory(dir=workroot) as tmp:
        p = subprocess.run([dash_path.absolute(), "-c", SHELL_SCRIPT], cwd=tmp,
                           capture_output=True, timeout=30,
                           env={"PATH": "/usr/bin:/bin", "LC_ALL": "C"})
    if p.returncode or p.stderr or not p.stdout:
        raise SystemExit(f"{dash_path} shell corpus failed ({p.returncode}, {p.stderr!r})")
    return p.stdout


def exercise_manifest(root, suite):
    with TemporaryDirectory(dir=root) as tmp:
        work = Path(tmp)
        (work / "tree/sub").mkdir(parents=True)
        (work / "tree/b.txt").write_text("b\n")
        (work / "tree/a.txt").write_text("a\n")
        (work / "tree/.secret").write_text("s\n")
        (work / "tree/sub/leaf").write_text("l\n")
        (work / "tree/link").symlink_to("a.txt")
        (work / "tree/broken").symlink_to("missing")
        expected = {}
        for out in callers(root, suite, "manifest", "examples/manifest.c"):
            for key, args in (
                ("flat", ["--flat", "tree"]),
                ("flat_all", ["--flat", "--hidden", "tree"]),
                ("phys", ["--physical", "tree"]),
                ("depth", ["--depth", "--physical", "--fs", "tree"]),
            ):
                p = subprocess.run([out.absolute(), *args], cwd=work, capture_output=True,
                                   timeout=20, env={"LC_ALL": "C"})
                if p.returncode or p.stderr or not p.stdout:
                    raise SystemExit(f"{out} {args} failed: {p!r}")
                if key not in expected:
                    expected[key] = p.stdout
                elif p.stdout != expected[key]:
                    raise SystemExit(f"{out} {args} mismatch: {p.stdout!r} vs {expected[key]!r}")
            bad = subprocess.run([out.absolute(), "--bogus"], cwd=work, capture_output=True,
                                 timeout=10, env={"LC_ALL": "C"})
            if bad.returncode != 2 or not bad.stderr:
                raise SystemExit(f"{out} bad option expected exit 2, got {bad!r}")
            miss = subprocess.run([out.absolute(), "no-such-dir"], cwd=work, capture_output=True,
                                  timeout=10, env={"LC_ALL": "C"})
            if miss.returncode != 1 or b"No such file or directory" not in miss.stderr:
                raise SystemExit(f"{out} missing dir expected exit 1, got {miss!r}")
    print(f"{root} manifest matched all modes and error statuses", flush=True)


def exercise_dash_and_configure(root, executable, suite):
    level = "O2" if suite else root.name
    dash_src = Path("build/dash").absolute()
    zlib_src = Path("build/zlib").absolute()
    cc_main = "npkcee" if suite else "gcc"
    ld_main = "npkld" if suite else "ld.lld"

    # Build a scratch sysroot for initial dash configure + build.
    sysroot, cc_wrap = write_sysroot(root, "gcc", "ld.lld", level, "static")
    dash_build = (root / "dash-build").absolute()
    if dash_build.exists():
        shutil.rmtree(dash_build)
    dash_build.mkdir()
    env = dict(os.environ)
    env["LC_ALL"] = "C"
    env["TZ"] = "UTC"
    subprocess.run([str(dash_src / "configure"), f"CC={cc_wrap}"],
                   cwd=dash_build, env=env, capture_output=True, text=True, check=True)
    subprocess.run(["make", "-j4"], cwd=dash_build, env=env, capture_output=True, text=True, check=True)
    dash_gcc = dash_build / "src/dash"
    executable(dash_gcc)

    # Compare POSIX shell corpus across glibc, musl, and npklibc dash builds.
    dash_glibc = build_dash_host(root, "glibc", level, dash_src, env)
    dash_musl = build_dash_host(root, "musl", level, dash_src, env)
    expected = run_shell_corpus(dash_glibc, root)
    if run_shell_corpus(dash_musl, root) != expected:
        raise SystemExit(f"{dash_musl} shell corpus differs from glibc")

    targets = [dash_gcc]
    if suite:
        for mode in ("static", "pie", "shared"):
            d = build_dash_npk(root, "npkcee", "npkld", level, dash_build, mode)
            if mode == "static":
                executable(d)
            targets.append(d)
        primary_dash = targets[1]  # npkcee fixed-static dash
    else:
        for mode in ("pie", "shared"):
            targets.append(build_dash_npk(root, "gcc", "ld.lld", level, dash_build, mode))
        if level == "O2":
            d_clang = build_dash_npk(root, "clang", "ld.lld", level, dash_build, "static")
            executable(d_clang)
            targets.append(d_clang)
        primary_dash = dash_gcc

    for d in targets:
        got = run_shell_corpus(d, root)
        if got != expected:
            raise SystemExit(f"{d} shell corpus differs from glibc:\n{got!r}\nvs\n{expected!r}")
    print(f"{root} dash 0.5.12 matched {len(expected)} bytes across {len(targets) + 2} builds", flush=True)

    # Run dash's own Autoconf configure USING our npklibc-built dash inside the scratch sysroot!
    self_dash = (root / "self-dash-configure").absolute()
    if self_dash.exists():
        shutil.rmtree(self_dash)
    self_dash.mkdir()
    cenv = dict(env)
    cenv["CONFIG_SHELL"] = str(primary_dash.absolute())
    cfg = subprocess.run([str(primary_dash.absolute()), str(dash_src / "configure"), f"CC={cc_wrap}"],
                         cwd=self_dash, env=cenv, capture_output=True, text=True, timeout=90, check=True)
    # Verify every reported 'no' line matches our classified interface inventory.
    no_lines = {line.strip() for line in cfg.stdout.splitlines() if line.strip().endswith("... no")}
    unexpected_no = no_lines - CLASSIFIED_NO
    if unexpected_no:
        raise SystemExit(f"unclassified configure 'no' results: {sorted(unexpected_no)}")
    for yes_line in EXPECTED_LFS64_YES:
        if yes_line not in cfg.stdout:
            raise SystemExit(f"self-configured dash missing LFS64 probe {yes_line!r}")
    cfg_h = (self_dash / "config.h").read_text()
    for macro in EXPECTED_HAVE:
        if f"#define {macro} 1" not in cfg_h:
            raise SystemExit(f"self-configured dash config.h missing {macro}")
    for fallback in FORBIDDEN_LFS64_FALLBACKS:
        if fallback in cfg_h:
            raise SystemExit(f"self-configured dash config.h unexpectedly fell back to {fallback!r}")
    if cfg_h != (dash_build / "config.h").read_text():
        raise SystemExit("self-configured dash config.h differs from host-shell configure")
    print(f"{root} npklibc dash self-configured dash ({len(EXPECTED_HAVE)} HAVE_* + 4 LFS64 verified, {len(no_lines)} gaps classified)", flush=True)

    # At -O2, also verify upstream dash --enable-glob linking real glob64/globfree64 + GLOB_NOMAGIC.
    if level == "O2" and not suite:
        gbuild = (root / "dash-glob-build").absolute()
        if gbuild.exists():
            shutil.rmtree(gbuild)
        gbuild.mkdir()
        subprocess.run([str(primary_dash.absolute()), str(dash_src / "configure"), "--enable-glob", f"CC={cc_wrap}"],
                       cwd=gbuild, env=cenv, capture_output=True, text=True, timeout=90, check=True)
        gcfg_h = (gbuild / "config.h").read_text()
        if "#define HAVE_GLOB 1" not in gcfg_h or "#define glob64 glob" in gcfg_h:
            raise SystemExit("dash --enable-glob did not select native glob64")
        subprocess.run(["make", "-j4"], cwd=gbuild, env=env, capture_output=True, text=True, timeout=90, check=True)
        dash_glob = gbuild / "src/dash"
        executable(dash_glob)
        nm_syms = subprocess.check_output(["nm", str(dash_glob)], text=True)
        if " glob64\n" not in nm_syms or " globfree64\n" not in nm_syms:
            raise SystemExit("dash --enable-glob binary did not link glob64/globfree64")
        if run_shell_corpus(dash_glob, root) != expected:
            raise SystemExit("dash --enable-glob shell corpus differs from glibc")
        gcheck = subprocess.run(
            [str(dash_glob), "-c", "printf '%s|%s\n' no_such_lit_804 no_such_wild_*"],
            cwd=gbuild, capture_output=True, text=True, timeout=15, env={"PATH": "/usr/bin:/bin", "LC_ALL": "C"},
        )
        if gcheck.returncode or gcheck.stdout != "no_such_lit_804|no_such_wild_*\n":
            raise SystemExit(f"dash --enable-glob NOMAGIC check failed: {gcheck!r}")
        print(f"{root} dash --enable-glob linked glob64/globfree64 and matched corpus", flush=True)

    # Run zlib's configure --static USING our npklibc-built dash inside the scratch sysroot and build minigzip!
    if suite:
        _, zcc = write_sysroot(root, "npkcee", "npkld", level, "static")
        ar_tool = "npkar"
    else:
        zcc = cc_wrap
        ar_tool = "ar"
    zwork = (root / "self-zlib").absolute()
    if zwork.exists():
        shutil.rmtree(zwork)
    shutil.copytree(zlib_src, zwork)
    zcfg = subprocess.run(
        [str(primary_dash.absolute()), "./configure", "--static",
         f"CC={zcc}", f"AR={ar_tool}", "CFLAGS=-O2 -DZ_NO_ADLER32_SIMD -DZ_NO_PCLMUL"],
        cwd=zwork, env=env, capture_output=True, text=True, timeout=90, check=True)
    for required in ("Checking for off64_t... Yes.", "Checking for fseeko... Yes.",
                     "Checking for strerror... Yes.", "Checking for unistd.h... Yes.",
                     "Checking for vsnprintf() in stdio.h... Yes."):
        if required not in zcfg.stdout:
            raise SystemExit(f"zlib configure missing {required!r}:\n{zcfg.stdout}")
    subprocess.run(["make", f"SHELL={primary_dash.absolute()}", "libz.a", "minigzip"],
                   cwd=zwork, env=env, capture_output=True, text=True, timeout=90, check=True)
    mini = zwork / "minigzip"
    executable(mini)
    for n in (0, 2047, 2048, 2049, 16385):
        data = (b"z\x00\xffnpk\n" * (n // 7 + 1))[:n]
        enc = subprocess.run([mini], input=data, capture_output=True, timeout=15, check=True).stdout
        dec = subprocess.run([mini, "-d"], input=enc, capture_output=True, timeout=15, check=True).stdout
        if dec != data:
            raise SystemExit(f"{mini} round-trip mismatch at {n} bytes")
    print(f"{root} npklibc dash configured and built zlib libz.a + minigzip ({cc_main}/{ld_main})", flush=True)


def exercise(root, executable, suite=False):
    for name in CASES:
        expected = None
        for out in callers(root, suite, name, f"tests/{name}.c"):
            with TemporaryDirectory(dir=root) as tmp:
                p = subprocess.run([out.absolute()], cwd=tmp, capture_output=True,
                                   timeout=30, env={"LC_ALL": "C", "LOGNAME": "tester"})
            if p.returncode or p.stderr or not p.stdout:
                raise SystemExit(f"{out} failed ({p.returncode}, {p.stderr[:160]!r})")
            if expected is None:
                expected = p.stdout
            elif p.stdout != expected:
                i = next((i for i, (a, b) in enumerate(zip(p.stdout, expected)) if a != b),
                         min(len(p.stdout), len(expected)))
                raise SystemExit(f"{out} differs at byte {i}: {p.stdout[i:i+48]!r} vs {expected[i:i+48]!r}")
        print(f"{root} {name} matched all {len(expected)} bytes", flush=True)

    exercise_manifest(root, suite)
    exercise_dash_and_configure(root, executable, suite)

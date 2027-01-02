"""Failed, repeated and side-by-side installations, build failures, and wrappers as configure scripts use them."""
from concurrent.futures import ThreadPoolExecutor
import hashlib
import os
from pathlib import Path
import re
import shlex
import shutil
import signal
import subprocess
from tempfile import TemporaryDirectory

from release_checks import ARTIFACTS, ROOT, TARGET, check, run_cmd

VERSION = "0.9.0"
SYSROOT = f"sysroot/{TARGET}/{VERSION}"
PROBE = """#ifdef __cplusplus
extern "C" {
#endif
long write(int, const void *, unsigned long);
double sqrt(double);
#ifdef __cplusplus
}
#endif
#ifdef SHARED
double half(double x) { return sqrt(x)/2; }
#else
volatile double four = 4;
int main() { write(1, sqrt(four) == 2 ? "ok" : "no", 2); }
#endif
"""


def script(name, *args, **options):
    return run_cmd([ROOT/"scripts"/name, *args], cwd=ROOT, **options)


def install(prefix, build, version=VERSION, *args, **options):
    return script("install.sh", f"--prefix={prefix}", f"--build-dir={build}", f"--version={version}",
                  "--no-build", "--verify", *args, **options)


def tree(prefix):
    def entry(path):
        if path.is_symlink():
            return os.readlink(path)
        return hashlib.sha256(path.read_bytes()).hexdigest() if path.is_file() else ""
    return {str(p.relative_to(prefix)): entry(p) for p in prefix.rglob("*")
            if not str(p.relative_to(prefix)).startswith(".npklibc-install.")}


def verify_manifest(prefix, version):
    run_cmd(["sha256sum", "--check", "--status", f"share/npklibc/{version}/MANIFEST.sha256"], cwd=prefix)


def prefixes(work):
    """Only the check function runs here, never an installation into a system directory."""
    def checked(path, rc):
        return run_cmd(["bash", "-c", 'source scripts/common.sh; check_safe_prefix "$1"', "_", path],
                       cwd=ROOT, expect_rc=rc)

    (work/"link").symlink_to("/usr")
    for bad in ("//", "//usr", "//etc", "///usr//local/", "/usr/./lib", work/"link", work/"link/local"):
        check(b"unsafe system prefix" in checked(bad, 1).stderr, f"accepted prefix {bad}")
    for good, expected in ((work/"new", work/"new"), (f"/{work}/a,b", work/"a,b")):
        check(checked(good, 0).stdout.decode() == f"{expected}\n", f"changed prefix {good}")


def reinstall(work, build):
    """A failure or a signal at any point leaves the old installation as it was."""
    prefix = work/"prefix"
    install(prefix, build)
    manifest = prefix/f"share/npklibc/{VERSION}/MANIFEST.files"
    manifest.write_text(manifest.read_text()+f"F {SYSROOT}/usr/include/dropped.h\n")
    for name in ("bin/own", f"{SYSROOT}/usr/lib/libown.a", f"{SYSROOT}/usr/include/own/own.h",
                 f"{SYSROOT}/usr/include/dropped.h"):
        (prefix/name).parent.mkdir(parents=True, exist_ok=True)
        (prefix/name).write_text(name)
    for name in ("lib/plugins", f"{SYSROOT}/usr/lib/empty"):
        (prefix/name).mkdir()
    before = tree(prefix)

    # The last copied library fails, or the installer and its copy get a signal.
    tools = work/"tools"
    tools.mkdir()
    for action, rc in (("exit 1", 1), ("TERM", 143), ("INT", 130), ("KILL", -9)):
        # A shell cannot trap a signal that was ignored when it started, as in a background job.
        if action == "INT" and signal.getsignal(signal.SIGINT) == signal.SIG_IGN:
            continue
        command = action if rc == 1 else f"kill -{action} $PPID; kill -{action} $$"
        (tools/"install").write_text(f"#!/bin/sh\ncase \"$*\" in *libnpkc.so.1*) {command};; esac\n"
                                     f"exec {shutil.which('install')} \"$@\"\n")
        (tools/"install").chmod(0o755)
        install(prefix, build, env=os.environ | {"PATH": f"{tools}:{os.environ['PATH']}"}, expect_rc=rc)
        check(tree(prefix) == before, f"copy with '{action}' changed the installation")
        left = list(prefix.glob(".npklibc-install.*"))
        check(len(left) == (rc == -9), f"copy with '{action}' left {left}")
        for path in left:
            shutil.rmtree(path)
    # The swap fails after the version directories and the wrappers were exchanged.
    pc = prefix/"lib/pkgconfig/npklibc.pc"
    text = pc.read_bytes()
    pc.unlink()
    pc.mkdir()
    (pc/"own").write_text("own")
    blocked = tree(prefix)
    check(b"Is a directory" in install(prefix, build, expect_rc=1).stderr, "swap failure has no message")
    check(tree(prefix) == blocked, "failed swap was not undone")
    shutil.rmtree(pc)
    pc.write_bytes(text)

    install(prefix, build)
    after = tree(prefix)
    check(set(before)-set(after) == {f"{SYSROOT}/usr/include/dropped.h"} and not set(after)-set(before),
          f"reinstall changed the file list: {set(before) ^ set(after)}")
    check(not list(prefix.glob(".npklibc-install.*")), "reinstall left its staging directory")
    verify_manifest(prefix, VERSION)
    script("uninstall.sh", f"--prefix={prefix}", f"--version={VERSION}")
    # Only the files and folders of other software stay, with the folders around them.
    kept = {"bin/own", f"{SYSROOT}/usr/lib/libown.a", f"{SYSROOT}/usr/include/own/own.h", "lib/plugins", f"{SYSROOT}/usr/lib/empty"}
    kept |= {str(folder) for name in kept for folder in Path(name).parents if folder != Path(".")}
    left = {str(path.relative_to(prefix)) for path in prefix.rglob("*")}
    check(left == kept, f"uninstall kept or removed the wrong files: {sorted(left ^ kept)}")


def spaces_survive(work):
    """Whether this pkg-config escapes a space in the argument of -isystem. pkgconf 1.8 does not."""
    probe = work/"p r/probe.pc"
    probe.parent.mkdir(parents=True)
    probe.write_text("Name: probe\nDescription: probe\nVersion: 1\nCflags: -isystem ${pcfiledir}\n")
    out = run_cmd(["pkg-config", "--cflags", "probe"], env=os.environ | {"PKG_CONFIG_PATH": str(probe.parent)}).stdout
    return shlex.split(out.decode()) == ["-isystem", str(probe.parent)]


def versions(work, build, cc):
    """Later versions leave earlier checksums and programs alone, and removal selects the newest one left."""
    source = work/"probe.c"
    source.write_text(PROBE)
    # The wrappers do not depend on pkg-config.
    spaced = work/"d e"
    install(spaced, build)
    for mode in ("static", "pie", "shared"):
        run_cmd([spaced/"bin/npk-cc", f"--cc={cc}", f"--mode={mode}", source, "-o", work/mode])
        check(run_cmd([work/mode]).stdout == b"ok", f"--mode={mode} failed in a prefix with a space")
    prefix = work/("a,b c" if spaces_survive(work) else "a,b")

    def linked(name):
        flags = run_cmd([prefix/"bin/npk-pkg-config", "--cflags", "--libs", "npklibc-shared"]).stdout.decode()
        flags = shlex.split(flags)
        split = flags.index("-pie")
        run_cmd([cc, *(["--ld-path=npkld"] if cc == "npkcee" else []), *flags[:split], source, *flags[split:],
                 "-o", work/name])
        check(run_cmd([work/name]).stdout == b"ok", f"{name} failed")
        return re.search(r"interpreter: .*/([0-9.]+)/usr/lib/ld-npk", run_cmd(["readelf", "-lW", work/name])
                         .stdout.decode())[1]

    install(prefix, build)
    check(linked("first") == VERSION, "npklibc-shared.pc does not name its version")
    for version in ("0.10.0", "0.11.0"):
        install(prefix, build, version)
    for version in (VERSION, "0.10.0", "0.11.0"):
        verify_manifest(prefix, version)
    run_cmd([prefix/"bin/npk-cc", f"--cc={cc}", "--mode=shared", source, "-o", work/"wrapped"])
    check(run_cmd([work/"wrapped"]).stdout == b"ok", "--mode=shared failed in a prefix with a comma")
    script("uninstall.sh", f"--prefix={prefix}", "--version=0.11.0")
    check(os.readlink(prefix/f"sysroot/{TARGET}/current") == "0.10.0", "removal did not select 0.10.0")
    for name in ("npklibc", "npklibc-pie", "npklibc-shared"):
        found = run_cmd([prefix/"bin/npk-pkg-config", "--modversion", name]).stdout
        check(found == b"0.10.0\n", f"{name}.pc reports {found} after removal")
    check(linked("second") == "0.10.0", "npklibc-shared.pc names a removed version")
    check(run_cmd([work/"first"]).stdout == b"ok", "a program of the first version stopped working")


def levels(work, build):
    """Metadata records the level that the artifacts were built at."""
    def recorded(name, *args):
        install(work/name, build, VERSION, *args)
        return re.search("build_level=(.*)", (work/name/f"share/npklibc/{VERSION}/METADATA").read_text())[1]

    (build/"build-level").write_text("-O0\n")
    check(recorded("found") == "-O0", "METADATA ignores the recorded level")
    check(b"was built at -O0" in install(work/"wrong", build, VERSION, "--level=-O2", expect_rc=1).stderr,
          "a wrong --level was accepted")
    (build/"build-level").unlink()
    check(recorded("none") == "unknown" and recorded("given", "--level=-O2") == "-O2", "wrong METADATA level")
    p = script("release.sh", f"--build-dir={build}", f"--out={work/'out'}", "--verify-reproducible", expect_rc=1)
    check(b"cannot be combined" in p.stderr and not (work/"out").exists(), "release.sh compared one build with itself")


def building(work):
    """Run build.sh with stand-in tools: a failed or stopped build leaves no artifacts."""
    (work/"scripts").mkdir()
    for name in ("scripts/build.sh", "scripts/common.sh", ".github/ci/pins.env", "VERSION"):
        (work/name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy(ROOT/name, work/name)
    (work/"scripts/abi.py").write_text("")
    (work/"scripts/archive_names.py").write_text(
        "import pathlib, sys\nout = pathlib.Path(sys.argv[1])\nout.mkdir(parents=True, exist_ok=True)\n"
        "for name in sys.argv[2:]: (out/pathlib.Path(name).name).touch()\n")
    tool = work/".tools/npk/npkc"
    tool.parent.mkdir(parents=True)
    tool.write_text('#!/bin/sh\ncase "$1" in */"$BAD".npk) exit 1;; esac\nsleep "${PAUSE:-0}"\n'
                    'while [ $# -gt 1 ]; do [ "$1" != -o ] || : > "$2"; shift; done\n')
    (work/"scripts/toolchain.sh").write_text("#!/bin/sh\n")
    for path in (tool, work/"scripts/toolchain.sh"):
        path.chmod(0o755)
    (work/"bin").mkdir()
    for name in ("llvm-link", "opt", "llc", "ld.lld", "nasm"):
        (work/"bin"/name).symlink_to(tool)
    (work/"bin/ar").write_text('#!/bin/sh\n: > "$2"\n')
    (work/"bin/ar").chmod(0o755)
    out = work/"build/O0"

    def build(jobs, **env):
        return subprocess.Popen(["scripts/build.sh", "-O0"], cwd=work, start_new_session=True,
                                env=os.environ | {"LLVM_BIN": str(work/"bin"), "BUILD_JOBS": str(jobs)} | env,
                                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def products():
        return {p.name for p in out.glob("*") if p.name in (*ARTIFACTS, "build-level")}

    for jobs in (1, 4):
        check(build(jobs).wait(30) == 0 and products() == {*ARTIFACTS, "build-level"}, "stand-in build failed")
        for bad in ("core", "bytes", "relocate"):
            check(build(jobs, BAD=bad).wait(30) == 1 and not products(), f"broken {bad} left {products()}")
    # Bash once looped forever here. Stop the whole group, and the script alone.
    for stop in (os.killpg, os.kill)*3:
        p = build(4, PAUSE="0.3")
        while not list(out.glob("core.ll")) and p.poll() is None:
            pass
        stop(p.pid, signal.SIGTERM)
        try:
            check(p.wait(30) != 0 and not products(), f"stopped build left {products()}")
        except subprocess.TimeoutExpired:
            os.killpg(p.pid, signal.SIGKILL)
            check(False, "stopped build did not end")


def wrapper(work, prefix, name, cc):
    """The forms of a compiler call that configure scripts depend on."""
    cxx = name == "npk-c++"
    language, source = ("c++", "probe.cc") if cxx else ("c", "probe.c")
    library = prefix/SYSROOT/"usr/lib"
    label = f"{name} with {cc}"
    (work/source).write_text(PROBE)
    (work/"bad.c").write_text("int main() { return 0 }\n")
    (work/"undefined.c").write_text(PROBE.replace("write", "no_such_function"))

    def call(*args, rc=0, data=b""):
        p = run_cmd([prefix/"bin"/name, f"--cc={cc}", "-O2", *args], cwd=work, input_bytes=data, expect_rc=None)
        check((p.returncode == 0) == (rc == 0), f"{label} {args} exited {p.returncode}: {p.stderr[:400]!r}")
        return p.stdout.decode()+p.stderr.decode()

    def runs(what="a.out"):
        out = run_cmd([work/what], cwd=work).stdout
        check(out == b"ok", f"{label}: {what} printed {out!r}")
        (work/what).unlink()

    def kind(path):
        return re.search(r"Type:\s+(\w+)", run_cmd(["readelf", "-hW", work/path]).stdout.decode())[1]

    def needed(path):
        return re.findall(r"NEEDED.*\[(.*)\]", run_cmd(["readelf", "-dW", work/path]).stdout.decode())

    # Questions without an input file.
    check("npklibc" in call("--version"), f"{label} --version")
    check(call("-v") and call("-dumpmachine").strip(), f"{label} -v or -dumpmachine printed nothing")
    check(call("-print-file-name=libc.a").strip() == str(library/"libc.a"), f"{label} -print-file-name")
    call(rc=1)
    # Stages before linking.
    probe = PROBE.encode()
    check("write" in call("-E", "-x", language, "-", data=probe), f"{label} -E")
    call("-S", source, "-o", "probe.s")
    call("-c", source, "-o", "probe.o")
    call("-o", "partial.o", "-r", source)
    check("main" in (work/"probe.s").read_text() and kind("probe.o") == kind("partial.o") == "REL", f"{label} -S, -c or -r")
    for option in ("-M", "-MM"):
        check("probe.o:" in call(option, source), f"{label} {option}")
    check(not call("-fsyntax-only", source), f"{label} -fsyntax-only printed a message")
    call("-fsyntax-only", "-x", language, "bad.c", rc=1)
    # Links. The program has no return statement, and -lm must not find the library of the host.
    (work/"args").write_text(f"-o 'a.out' -D\"Q=a b\" -x {language}\n{source}\n")
    for args in (("-x", language, "-", "-lm"), ("-x", language, source, "-lm"), (source, "-lc", "-lm", "-lpthread"),
                 ("-o", "a.out", source), ("@args", "-lm"), ("partial.o", "-lm"), ("-static", source, "-lm"),
                 ("--mode=shared", "-static", source, "-lm"), ("--mode=pie", source, "-lm"),
                 ("--mode=shared", source, "-lm", "-ldl")):
        call(*args, "-Wl,-Map,map.txt", data=probe)
        host = re.findall(r"(?m)(?:^|[\s(])(/(?:usr/)?lib\S*)", (work/"map.txt").read_text())
        host = [f for f in host if not re.fullmatch(r"\S*/gcc/x86_64-\S+/[\d.]+/libgcc\.a(\(\S*)?", f)]  # part of the compiler
        check(not host, f"{label} {args} linked {host[:3]}")
        runs()
    call("-x", language, "undefined.c", rc=1)
    # Libraries have no startup files, and -lc is the shared runtime.
    for args, expected in (((), []), (("-lc", "-lm"), ["libnpkc.so.1"])):
        call("-shared", "-DSHARED", "-Wl,-soname,libhalf.so", source, *args, "-o", "libhalf.so")
        check(kind("libhalf.so") == "DYN" and needed("libhalf.so") == expected, f"{label} -shared {args}")
    call("--mode=shared", source, f"-Wl,--no-as-needed,-rpath,{work}", "libhalf.so", "-o", "user")
    check("libhalf.so" in needed("user"), f"{label} dropped a library")
    runs("user")


def linker(work, prefix, cc, ld):
    (work/"probe.c").write_text(PROBE)
    for mode in ("static", "pie", "shared"):
        call = [prefix/"bin/npk-ld", f"--ld={ld}", f"--mode={mode}"]
        run_cmd([prefix/"bin/npk-cc", f"--cc={cc}", f"--mode={mode}", "-c", "probe.c", "-o", "probe.o"], cwd=work)
        run_cmd([*call, "-r", "probe.o", "-o", "partial.o"], cwd=work)
        run_cmd([*call, "partial.o", "-lm", "-o", mode], cwd=work)
        check(run_cmd([work/mode]).stdout == b"ok", f"npk-ld --ld={ld} --mode={mode}")
    run_cmd([prefix/"bin/npk-cc", f"--cc={cc}", "-shared", "-DSHARED", "-c", "probe.c", "-o", "half.o"], cwd=work)
    run_cmd([prefix/"bin/npk-ld", f"--ld={ld}", "-shared", "half.o", "-o", "libhalf.so"], cwd=work)
    check("INTERP" not in run_cmd(["readelf", "-lW", work/"libhalf.so"]).stdout.decode(), "npk-ld -shared")


def exercise(root, suite=False):
    main = "npkcee" if suite else "gcc"
    pairs = [("npk-cc", "npkcee")] if suite else [("npk-cc", "gcc"), ("npk-cc", "clang"),
                                                  ("npk-c++", "g++"), ("npk-c++", "clang++")]
    with TemporaryDirectory(prefix="npklibc-packaging-") as name, ThreadPoolExecutor(4) as pool:
        work = Path(name).resolve()

        def folder(part):
            (work/part).mkdir()
            return work/part

        install(work/"prefix", root.resolve())
        builds = []
        for part in ("reinstall", "versions", "levels"):
            builds.append(folder(part+"-build"))
            for artifact in ARTIFACTS:
                (builds[-1]/artifact).symlink_to((root/artifact).resolve())
        tasks = [pool.submit(reinstall, folder("reinstall"), builds[0]),
                 pool.submit(versions, folder("versions"), builds[1], main),
                 pool.submit(levels, folder("levels"), builds[2]),
                 pool.submit(prefixes, folder("prefixes")), pool.submit(building, folder("building"))]
        tasks += [pool.submit(wrapper, folder(f"{n}-{cc}"), work/"prefix", n, cc) for n, cc in pairs]
        tasks += [pool.submit(linker, folder(ld), work/"prefix", main, ld)
                  for ld in (["npkld"] if suite else ["ld.lld", "ld.bfd"])]
        for task in tasks:
            task.result()
    print(f"{root} packaging: failed installs, versions, builds and {len(pairs)} compiler wrappers passed")

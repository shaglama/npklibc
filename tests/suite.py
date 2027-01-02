"""Local end-to-end checks with npkcee callers and the suite archive."""
from pathlib import Path
from cc import compile_c
from pixels import exercise
import file_programs
import floating
import trans_oracle
import advanced
import bessel
import locale_checks
import wide_checks
import lua_checks
import tls_checks
import pie_checks
import loader_checks
import loader_edges
import binding_checks
import module_checks
import unix_checks
import ipc_checks
import shell_checks
import profile_checks
import install_checks
import release_checks
import abi_feasibility
import thread_checks
import network_checks
import message_checks
import resolver_checks
import sqlite_checks
import programs
import system_programs
from run import executable, file_case, require, run, variadic, check_diagnostics

root = Path("build/suite")
require(run(root / "perf_guards") == b"perf_guards ok\n", "npkcee perf_guards failed")
release_checks.exercise(root, executable, suite=True)
install_checks.exercise(root, suite=True)
abi_feasibility.exercise(root, suite=True)
profile_checks.exercise(root, suite=True)
shell_checks.exercise(root, executable, suite=True)
ipc_checks.exercise(root, suite=True)
unix_checks.exercise(root, suite=True)
module_checks.exercise(root, suite=True)
binding_checks.exercise(root, suite=True)
loader_checks.exercise(root, suite=True)
loader_edges.exercise(root, suite=True)
pie_checks.exercise(root, suite=True)
sqlite_checks.exercise(root, executable, suite=True)
resolver_checks.exercise(root, executable, run, suite=True)
message_checks.exercise(root, executable, run, suite=True)
network_checks.exercise(root, executable, run, suite=True)
thread_checks.cancellation(root, executable, run, suite=True)
thread_checks.primitives(root, executable, run, suite=True)
thread_checks.synchronization(root, executable, run, suite=True)
thread_checks.exercise(root, executable, run, suite=True)
tls_checks.exercise(root, executable, run, suite=True)
lua_checks.exercise(root, executable, suite=True)
locale_checks.exercise(root, suite=True)
wide_checks.exercise(root, suite=True)
floating.exercise(root, suite=True)
trans_oracle.exercise(root, suite=True)
advanced.exercise(root, suite=True)
bessel.exercise(root, suite=True)
variadic(Path("build/O2"), ["npkcee"], root, newer="c23")
check_diagnostics(root / "diagnostics")
for name in ("compare", "numbers", "render", "pixels"):
    src = "examples/pixels.c" if name == "pixels" else f"tests/{name}.c"
    host = root / (name + "-host")
    target = root / name
    compile_c(src, host, "glibc", flags=["-I.tools/qoi"])
    check = exercise if name == "pixels" else lambda runner, path: runner(path)
    expected = check(run, host)
    actual = check(run, target)
    (root / (name + "-host.trace")).write_bytes(expected)
    (root / (name + "-npkcee.trace")).write_bytes(actual)
    require(expected == actual, f"npkcee {name} differs from glibc")
    print(f"npkcee {name} matched {len(actual)} bytes")

for name in ("text", "util", "heap", "scan"):
    run(root / name)
run(root / "heap", "limits", limited=True)
file_case(root / "descriptors")
file_case(root / "streams")
file_case(root / "memory")
require(run(root / "finish", "m", status=44) == b"CBA", "npkcee handler order")

file_programs.exercise(run, root / "copy", root / "qoi_file", root / "pixels-host")

native = programs.exercise(run, *programs.build(Path("build/O2"), "glibc"))
actual = programs.exercise(run, *programs.build(root, "npklibc", "npkcee"))
require(actual == native, "npkcee XXH64 or gzip bytes differ from glibc")

system_programs.services(root, suite=True)
system_programs.applications(root, executable, suite=True)

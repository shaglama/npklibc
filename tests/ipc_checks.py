"""Exercise Linux IPC with fresh object names and bounded child lifetimes."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import uuid

from cc import compile_c

CASES = ("named", "queues", "scheduling", "async")


def exercise(root, suite=False):
    targets = [("npklibc","npkcee")] if suite else [("npklibc","gcc"), ("npklibc","clang")]
    for name in CASES:
        expected = None
        for lib,cc in [("glibc","gcc"), ("musl","gcc")]+targets:
            out = root/f"{name}-{lib}-{cc}"
            compile_c(f"tests/{name}.c",out,lib,"O2" if suite else root.name,cc=cc,
                      flags=["-DNPK"] if lib=="npklibc" else ["-DMUSL"] if lib=="musl" else [])
            leaf = "npklibc-"+uuid.uuid4().hex
            try:
                with TemporaryDirectory(dir=root) as tmp:
                    p = subprocess.run([out.absolute(),"/"+leaf],cwd=tmp,capture_output=True,
                                       timeout=30,env={"LC_ALL":"C"})
                if p.returncode or p.stderr or not p.stdout:
                    raise SystemExit(f"{out} failed ({p.returncode}, {p.stderr[:160]!r})")
                if expected is None:
                    expected = p.stdout
                if p.stdout!=expected:
                    raise SystemExit(f"{out} output {p.stdout[:80]!r} expected {expected[:80]!r}")
            finally:
                (Path("/dev/shm")/(leaf+"-mem")).unlink(missing_ok=True)
                for folder,prefix in (("/dev/shm",""),("/dev/shm","sem."),("/dev/mqueue","")):
                    (Path(folder)/(prefix+leaf)).unlink(missing_ok=True)
        print(f"{root} {name} matched all {len(expected)} bytes",flush=True)

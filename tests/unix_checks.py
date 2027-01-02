"""Hermetic account databases, message services and text processing across three C libraries."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from cc import LOCAL, compile_c
from loader_checks import program
from pie_checks import PACK, link


def fixtures(root):
    for leaf in ("fb.txt","fa.txt",".fa.txt"):
        (root/leaf).touch()
    (root/"passwd").write_bytes(b"# comment\nbad\nana:x:100:11:Ana #1:/a:/bin/sh\nbob::101:21::/:")
    (root/"group").write_bytes(
        b"# note\nwrong:x::\nbad:x:4294967296:ana\nextra:x:12:ana:extra\n"
        b"build:x:11:ana,bob\nstaff::21:\nops:x:4000000000:ann,ana\r\nlarge:x:22:"
        + b"z"*4097 + b"\nalias:x:11:ana")


def binaries(root, name, level, targets):
    source = f"tests/{name}.c"
    for lib,cc in [("glibc","gcc"),("musl","gcc")]+targets:
        out = root/f"{name}-{lib}-{cc}"
        compile_c(source,out,lib,level,cc=cc,flags=["-DNPK"] if lib=="npklibc" else [])
        yield out
        if lib!="npklibc" or level!="O2":
            continue
        ld = {"gcc":"ld.lld", "clang":"ld.bfd", "npkcee":"npkld"}[cc]
        for mode in ("pie","shared"):
            exe = root/f"{name}-{cc}-{mode}"
            obj = exe.with_suffix(".o")
            flags = ["-fPIE"] if mode=="pie" else ["-fPIC","-ftls-model=initial-exec"]
            # The shared library binds its own hidden file paths. Keep
            # fixture-specific lookups in the two static configurations.
            if mode=="pie" or name in ("convert","regex","catalogs","monetary"):
                flags.append("-DNPK")
            subprocess.run([cc,"-std=c17",*LOCAL,"-fno-builtin","-O2",*flags,"-c",source,"-o",obj],check=True)
            if mode=="pie":
                link(root,obj,exe,ld,flags=PACK)
            else:
                program(root,ld,exe,obj,search=str(root.absolute()))
            yield exe


def exercise(root, suite=False):
    level = "O2" if suite else root.name
    targets = [("npklibc","npkcee")] if suite else [("npklibc","gcc"),("npklibc","clang")]
    for name in ("groups","convert","regex","words","catalogs","monetary","logs"):
        expected = None
        for out in binaries(root,name,level,targets):
            with TemporaryDirectory(dir=root) as tmp:
                fixtures(Path(tmp))
                p = subprocess.run([out.absolute()],cwd=tmp,env={"LC_ALL":"C","VALUE":"one two","HOME":"/home/demo"},timeout=15,capture_output=True)
            if p.returncode or p.stderr or not p.stdout:
                raise SystemExit(f"{out} failed ({p.returncode}, {p.stderr[:120]!r})")
            if expected is None:
                expected = p.stdout
            if p.stdout!=expected:
                i = next((i for i,(x,y) in enumerate(zip(p.stdout,expected)) if x!=y),min(len(expected),len(p.stdout)))
                raise SystemExit(f"{out} differs from glibc at byte {i} ({p.stdout[i:i+48]!r} vs {expected[i:i+48]!r})")
        print(f"{root} {name} matched all {len(expected)} bytes",flush=True)

    for lib,cc in [("glibc","gcc"),("musl","gcc")]+targets:
        out = root/f"findtext-{lib}-{cc}"
        compile_c("examples/findtext.c",out,lib,level,cc=cc)
        with TemporaryDirectory(dir=root) as tmp:
            (Path(tmp)/"a.log").write_text("ready\nerror 12\n")
            (Path(tmp)/"b.log").write_text("x"*2049+"\nerror 3")
            (Path(tmp)/"more text").write_text("warning 42\n")
            cases = [(r"^(error|warning) [[:digit:]]+$", '*.log "$EXTRA"', 0,
                      b"a.log:2:error 12\nb.log:2:error 3\nmore text:1:warning 42\n"),
                     ("missing", "*.log", 1, b"")]
            if lib=="npklibc":
                cases += [("error", "$(touch marker)", 2, b""), ("[", "*.log", 2, b"")]
            for pattern,files,status,data in cases:
                p = subprocess.run([out.absolute(),pattern,files],cwd=tmp,timeout=15,capture_output=True,
                                   env={"LC_ALL":"C","EXTRA":"more text"})
                if (p.returncode!=status or p.stdout!=data or bool(p.stderr)!=(status==2)
                        or (Path(tmp)/"marker").exists()):
                    raise SystemExit(f"{out} findtext {pattern!r} failed: {p!r}")
    print(f"{root} findtext matched selected lines and exit statuses",flush=True)

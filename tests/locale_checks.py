"""Run independent locale callers in processes with controlled environments."""
import subprocess

from cc import compile_c


def check(path, args=(), env=None, status=0, error=b""):
    if env is None:
        env = {"LC_ALL": "C.UTF-8"}
    proc = subprocess.run([path,*args],env=env,capture_output=True,timeout=20)
    if proc.returncode!=status or proc.stderr!=error:
        raise SystemExit(f"{path} {args} exited {proc.returncode}, stderr {proc.stderr!r}")
    return proc.stdout


def exercise(root,suite=False):
    level = "O2" if suite else root.name
    refs = [("glibc","gcc"),("musl","gcc")]
    callers = [("npklibc","npkcee")] if suite else [("npklibc","gcc"),("npklibc","clang")]
    expected = None
    for library,cc in refs+callers:
        path = root / f"locales-{library}-{cc}"
        compile_c("tests/locales.c",path,library,level,cc=cc)
        data = check(path)
        path.with_suffix(".trace").write_bytes(data)
        if len(data)!=1392:
            raise SystemExit(f"{path} incomplete locale transcript, got {len(data)} bytes")
        if expected is None:
            expected = data
        if data!=expected:
            offset = next(i for i,(a,b) in enumerate(zip(data,expected)) if a!=b)
            raise SystemExit(f"{path} locale differs from glibc at byte {offset}")
        if library!="npklibc":
            continue
        path = root / f"locale_state-{cc}"
        compile_c("tests/locale_state.c",path,library,level,cc=cc)
        if check(path):
            raise SystemExit(f"{path} unexpected output")
        demo = root / f"locale-{cc}"
        compile_c("examples/locale.c",demo,library,level,cc=cc)
        ascii_line = b"LC_CTYPE=C  encoding=ANSI_X3.4-1968  max bytes=1\n"
        utf8_line = b"LC_CTYPE=C.UTF-8  encoding=UTF-8  max bytes=4\n"
        day = b"  Thursday, 29 February 2024\n"
        for args,env,line,calendar in [
            ((),{},ascii_line,b"C"),
            ((),{"LANG":"C.utf8","LC_TIME":"POSIX"},utf8_line,b"C"),
            ((),{"LC_CTYPE":"C","LC_ALL":"C.UTF-8"},utf8_line,b"C.UTF-8"),
            (("C",),{"LANG":"unknown"},ascii_line,b"C"),
        ]:
            if check(demo,args,env)!=line+b"LC_TIME="+calendar+day:
                raise SystemExit(f"{demo} wrong locale for {args} with {env}")
        if check(demo,("unsupported",),status=1,error=b"unsupported locale\n"):
            raise SystemExit(f"{demo} wrote output for an invalid name")
        if check(demo,("C","C"),status=2,error=b"usage: locale [name]\n"):
            raise SystemExit(f"{demo} wrote output for invalid arguments")
        print(f"{root} {cc} locale state, demo and {len(expected)} reference bytes passed",flush=True)

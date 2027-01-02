"""Compare numeric addresses with an independent model and test local endpoints."""
from ipaddress import IPv4Address, IPv6Address
import random
from cc import compile_c


def corpus():
    rng = random.Random(606)
    for i in range(256):
        yield 4, str(IPv4Address(bytes([i,255-i,i%10,i*3%256])))
        yield 4, str(IPv4Address(rng.getrandbits(32)))
        fields = [rng.randrange(1,65536) if i & (1<<j) else 0 for j in range(8)]
        ip = IPv6Address(sum(x << (112-16*j) for j,x in enumerate(fields)))
        yield 6, ip.exploded.upper()
        yield 6, ip.compressed
        yield 6, str(IPv6Address(rng.getrandbits(128)))
        yield 6, "::ffff:192.0.2."+str(i)
    for s in ("::","::1","::2","::1234","::1:0","::ffff:0:1","::192.0.2.1","::ffff:255.255.255.255",
              "1:2:3:4:5:6:192.0.2.1","ffff:ffff:ffff:ffff:ffff:ffff:255.255.255.255","1::10.0.0.2",
              "2001:DB8::ffff:0:1","1:0:0:2:0:0:3:4","1:2:3:4:5:6:7::","::1:2:3:4:5:6:7"):
        yield 6, s
    for s in ("","1","127.1","01.2.3.4","1.2.3.00","1.2.3.256","0x7f.0.0.1","-1.0.0.1","1.2.3.",
              ".1.2.3","1..2.3","1.2.3.4.","1.2.3.4.5","1.2.3.4x"," 1.2.3.4","1.2.3.4 ","1.2.3.+4"):
        yield 4, s
    for s in ("",":",":::","1:",":1","1:::2","1::2::3","2001:db8:0:1:2:3:4","::g","::12345",
              "1:2:3:4:5:6:7:8:9","1:2:3:4:5:6:7:8::","::1:2:3:4:5:6:7:8","::ffff:123.4.5.256",
              "::1.2.3","::01.2.3.4","1.2.3.4","1.2.3.4::","1:2:3:4:5:6:7:1.2.3.4","::1 ","[::1]","::0x1"):
        yield 6, s
    for size in (2047,2048,2049,4093):
        yield 4, "0"*size
        yield 6, "f"*size


def addresses(path, lib, run):
    rows = list(corpus())
    data = "".join(f"{v}{s}\n" for v,s in rows).encode()
    results = run(path, data=data).splitlines()
    if len(results)!=len(rows):
        raise SystemExit(f"{path} returned {len(results)} of {len(rows)} address rows")
    for (v,s),actual in zip(rows,results):
        try:
            ip = (IPv4Address if v==4 else IPv6Address)(s)
        except ValueError:
            expected = b"-"
        else:
            text = str(ip)
            if v==6 and ip.ipv4_mapped is not None:
                text = "::ffff:"+str(ip.ipv4_mapped)
            elif v==6 and 65536<=int(ip)<=0xffffffff and lib!="musl":
                text = "::"+str(IPv4Address(int(ip)))
            elif lib=="musl" and v==6 and text.startswith("::"):
                # In a tie the pinned musl prefers an interior run to a leading
                # one. Match its exact spelling, including the uncompressed prefix.
                words = [w.lstrip("0") or "0" for w in ip.exploded.split(":")]
                n = next((i for i,w in enumerate(words) if w!="0"),8)
                for i in range(n+1,8-n):
                    if words[i:i+n]==["0"]*n:
                        text = ":".join(words[:i])+"::"+":".join(words[i+n:])
                        break
            expected = f"{ip.packed.hex()} {text}".encode()
        if actual!=expected:
            raise SystemExit(f"{path} IPv{v} {s[:55]!r} got {actual!r}, expected {expected!r}")
    return len(rows)


def exercise(root, executable, run, suite=False):
    level = "O2" if suite else root.name
    callers = [("npklibc","npkcee")] if suite else [
        ("npklibc","gcc"), ("npklibc","clang"), ("glibc","gcc"), ("musl","gcc")]
    for lib,cc in callers:
        names = ["inet","inet_legacy","sockets","events","net_cancel","net_names"]
        for name in names:
            path = root/f"{name}-{lib}-{cc}"
            flags = ["-DNPK"] if lib=="npklibc" else ["-pthread"]
            if lib!="musl":
                flags.append("-DPWAIT2")
            compile_c(f"tests/{name}.c",path,lib,level,cc,flags=flags)
            if lib=="npklibc":
                executable(path)
            if name=="inet":
                count = addresses(path,lib,run)
            elif run(path):
                raise SystemExit(f"{path} unexpected output")
        path = root/f"relay-{lib}-{cc}"
        compile_c("examples/relay.c",path,lib,level,cc)
        if lib=="npklibc":
            executable(path)
        for size in (0,1,2047,2048,2049,65537,1048576):
            data = random.Random(size).randbytes(size)
            if run(path,data=data)!=data:
                raise SystemExit(f"{path} relay changed the {size}-byte input")
        print(f"{root} {lib} {cc} {count} addresses, sockets, readiness and relay passed",flush=True)

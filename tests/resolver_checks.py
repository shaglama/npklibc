"""Private name databases and a loopback-only DNS server, without system configuration changes."""
from contextlib import contextmanager
from errno import EADDRINUSE
from ipaddress import ip_address
from pathlib import Path
from random import Random
from select import select
from socket import getaddrinfo, socket, AF_INET, AF_INET6, SOCK_DGRAM, SOCK_STREAM
from struct import pack, unpack_from
from resource import RLIMIT_NOFILE, setrlimit
from subprocess import run as invoke
from tempfile import TemporaryDirectory
from threading import Event, Thread
from time import monotonic, sleep

from cc import compile_c

MAX_NAME=".".join(["a"*63]*3+["b"*61])


def files(tmp):
    (tmp/"hosts").write_text("# ignored\nbad server.test\n" + "#x\n"*6200 +
        "192.0.2.8 server.test  alias.test\tanother # comment\n"
        "192.0.2.8 server.test alias.test\n2001:db8::8 server.test alias.test\n"
        "192.0.2.9 www.example.net\n192.0.2.7 v4.test")
    (tmp/"services").write_text("fake 65536/tcp www\nweb 8000/tcp www http\n"
                               "web-udp 8001/udp www onlyudp # note\n"
                               "web-stream 8002/sctp www\nrelay 8003/multipath-tcp\n")
    (tmp/"resolv.conf").write_text("nameserver 127.0.0.1:1\ndomain test\noptions attempts:1 timeout:1\n")


def wire(name):
    return b"".join(bytes([len(x)])+x.encode() for x in name.split("."))+b"\0"


def record(kind, data, owner=b"\xc0\x0c"):
    return owner+pack("!HHIH",kind,1,60,len(data))+data


SOA=record(6,wire("ns.test")+wire("admin.test")+pack("!5I",1,2,3,4,5),wire("test"))
# RFC 2317 delegations and other data can use labels outside host names.
ODD=wire("0/25.2.test")


def question(q):
    names=[]
    i=12
    while q[i]:
        n=q[i]
        names.append(q[i+1:i+1+n].decode())
        i+=n+1
    kind,cls=unpack_from("!HH",q,i+1)
    if q[2:12]!=pack("!5H",256,1,0,0,0) or cls!=1 or i+5!=len(q):
        raise ValueError(q)
    return ".".join(names).lower(),kind


def replies(q,tcp,events,mode=None):
    name,kind=question(q)
    events.append((name,kind,tcp))

    def answer(*records,flags=0x8180,authority=(),additional=()):
        header=pack("!5H",flags,1,len(records),len(authority),len(additional))
        return q[:2]+header+q[12:]+b"".join(records+authority+additional)

    ip=ip_address("192.0.2.44" if kind==1 else "2001:db8::44").packed
    addr=record(kind,ip)
    # A whole server can misbehave, or one zone of it.
    if mode=="silent":
        return []
    if mode=="junk":
        return [answer(addr[:-1])]
    if mode:
        return [answer(flags=0x8180|mode)]
    for zone,code in ((".rf.test",5),(".sf.test",2)):
        if name.endswith(zone):
            return [answer(flags=0x8180|code)]
    if kind==12:
        if name in (ip_address(a).reverse_pointer for a in ("192.0.2.44","2001:db8::44")):
            return [answer(record(12,wire("host.test")))]
        if name=="1.2.0.192.in-addr.arpa":
            target=wire("1.0/25.2.0.192.in-addr.arpa")
            return [answer(record(5,target),record(12,wire("classless.test"),target))]
        if name=="2.2.0.192.in-addr.arpa":
            return [answer(record(12,wire("bad/name.test")))]
        return [answer(flags=0x8183)]
    if name=="alias.test":
        # The CNAME target references the suffix of the question.
        target=b"\x04host\xc0\x12"
        return [answer(record(1,b"\x01"*4,wire("unrelated.test")),
                       record(kind,ip,wire("host.test")),record(5,target))]
    if name=="follow.test":
        return [answer(record(5,wire("host.test")))]
    if name=="loop.test":
        return [answer(record(5,b"\xc0\x0c"))]
    if name=="badlen.test":
        return [answer(addr[:-1])]
    if name=="cycle.test":
        offset=0xc000+len(q)+12
        return [answer(record(5,pack("!H",offset)))]
    if name=="outside.test":
        return [answer(record(5,b"\xff\xff"))]
    if name=="extra.test":
        return [answer(addr,addr[:-1])]
    if name=="noise.test":
        wrong=answer(record(1,b"\x01"*4))
        return [bytes([wrong[0]^1])+wrong[1:],wrong.replace(b"noise",b"other"),
                wrong[:len(q)-4]+pack("!HH",28,1)+wrong[len(q):],answer(addr)]
    if name=="foreign.test":
        return [answer(record(kind,ip,wire("elsewhere.test")))]
    if name=="maxalias.test":
        return [answer(record(5,wire(MAX_NAME)))]
    if name=="full.test":
        return [answer(*(record(1,ip[:-1]+bytes([n])) for n in range(1,56)))]
    if name=="authority.test":
        return [answer(addr,authority=(addr[:-1],))]
    if name=="addition.test":
        return [answer(addr,additional=(addr[:-1],))]
    if name=="glue.test":
        return [answer(additional=(addr,))]
    if name=="zero.test":
        return [answer(record(5,b"\0"))]
    # One address type fails and the other is usable.
    if name in ("norefused.test","nonotimp.test","nojunk.test"):
        if kind==1:
            return [answer(addr)]
        return [answer(addr[:-1]) if name=="nojunk.test" else
                answer(flags=0x8185 if name=="norefused.test" else 0x8184)]
    if name=="no4.test":
        return [answer(flags=0x8185) if kind==1 else answer(addr)]
    if name=="drop.test":
        return [answer(addr)] if kind==1 else []
    if name=="v4only.test":
        return [answer(addr)] if kind==1 else [answer(authority=(SOA,))]
    if name in ("cname.test","plain.test"):
        target=record(5,wire("v4only.test"))
        if kind==1:
            return [answer(target,record(1,ip,wire("v4only.test")))]
        # Without the SOA the alias needs a question of its own.
        return [answer(target,authority=(SOA,) if name=="cname.test" else ())]
    if name=="oddauth.test":
        return [answer(addr,authority=(record(2,wire("ns.test"),ODD),))]
    if name=="oddadd.test":
        return [answer(addr,additional=(record(1,ip,ODD),))]
    if name=="oddalias.test":
        return [answer(record(5,ODD),record(kind,ip,ODD))]
    if name=="oddfollow.test":
        return [answer(record(5,wire("x/y.test")))]
    if name=="x/y.test":
        return [answer(record(5,wire("host.test")),record(kind,ip,wire("host.test")))]
    if name=="dotted.test":
        # A dot inside a label is not the separator of "v4only.test".
        return [answer(record(5,b"\x0bv4only.test\0"),record(kind,ip,wire("v4only.test")))]
    if name=="trail.test":
        return [answer(addr)+b"\0\0"]
    if name=="repeat.test":
        alias=record(5,wire("host.test"))
        return [answer(alias,alias,record(kind,ip,wire("host.test")))]
    if name=="conflict.test":
        return [answer(record(5,wire("host.test")),record(5,wire("v4only.test")),record(kind,ip,wire("host.test")))]
    if name=="mixed.test":
        # Noise, the wrong type and a foreign ID precede each answer.
        other=answer(addr).replace(pack("!HH",kind,1),pack("!HH",29-kind,1))
        return [b"\0\0\0",other,bytes([q[0]^1])+answer(addr)[1:],answer(addr)]
    if name=="multiple.test":
        return [answer(addr,record(5,wire("host.test")))]
    if name in ("chain.test","cycle2.test"):
        target="chain.test" if name=="cycle2.test" else "cycle2.test"
        return [answer(record(5,wire(target)))]
    if name=="empty.test":
        return [answer()]
    if name=="retry.test" and events.count((name,kind,tcp))==1:
        return [answer(flags=0x8182)]
    if name=="later.test":
        return [answer(flags=0x8182)]
    if name=="silent.test":
        return []
    if name in ("large.test","short.test","halftcp.test"):
        if name=="halftcp.test" and kind==28:
            return [answer(addr)]
        if not tcp:
            return [answer(flags=0x8380)]
        return [answer(record(16,b"\xff"+b"X"*255+b"\xff"+b"Y"*255),addr)]
    if name=="multi.test":
        return [answer(addr,addr,record(kind,ip[:-1]+b"\x45"))]
    if name in ("host.test","retry.test","local.office.test",MAX_NAME):
        return [answer(addr)]
    return [answer(flags=0x8183)]


def read_exact(sock,n):
    data=b""
    while len(data)<n:
        chunk=sock.recv(n-len(data))
        if not chunk:
            raise ValueError("early TCP EOF")
        data+=chunk
    return data


@contextmanager
def listeners(family,host,port=0):
    # A kernel-assigned TCP port may already be in use by a UDP socket.
    for attempt in range(16):
        with socket(family,SOCK_STREAM) as tcp,socket(family,SOCK_DGRAM) as udp:
            # A link-local address needs the zone in its socket address.
            tcp.bind(getaddrinfo(host,port,family,SOCK_STREAM)[0][4])
            port=tcp.getsockname()[1]
            try:
                udp.bind(getaddrinfo(host,port,family,SOCK_DGRAM)[0][4])
            except OSError as exc:
                if exc.errno!=EADDRINUSE or attempt==15:
                    raise
                continue
            tcp.listen()
            yield tcp,udp,port
            return


@contextmanager
def server(family=AF_INET,mode=None,host=None,port=0):
    host=host or ("127.0.0.1" if family==AF_INET else "::1")
    with listeners(family,host,port) as (tcp,udp,port):
        stop=Event()
        events=[]
        held=[]
        failures=[]

        def serve():
            try:
                while not stop.is_set():
                    for s in select([tcp,udp],[],[],0.05)[0]:
                        if s is udp:
                            q,peer=s.recvfrom(512)
                            if question(q)[0]=="pair.test":
                                # Answer neither question before both have arrived.
                                held.append((q.replace(b"\x04pair",b"\x04host"),q,peer))
                                if len(held)==2:
                                    if held[0][2]==held[1][2]:
                                        raise ValueError("A and AAAA share a port")
                                    for sent,q,peer in reversed(held):
                                        for data in replies(sent,False,events):
                                            s.sendto(data.replace(b"\x04host",b"\x04pair",1),peer)
                                    held.clear()
                                continue
                            for data in replies(q,False,events,mode):
                                s.sendto(data,peer)
                        else:
                            conn,_=s.accept()
                            with conn:
                                conn.settimeout(3)
                                q=read_exact(conn,int.from_bytes(read_exact(conn,2),"big"))
                                data,=replies(q,True,events,mode)
                                frame=pack("!H",len(data))+data
                                conn.sendall(frame[:1])
                                sleep(0.005)
                                conn.sendall(frame[1:19])
                                if question(q)[0]!="short.test":
                                    sleep(0.005)
                                    conn.sendall(frame[19:])
            except Exception as exc:
                failures.append(exc)

        thread=Thread(target=serve,daemon=True)
        thread.start()
        try:
            yield (host if family==AF_INET else "[::1]")+f":{port}",events
        finally:
            stop.set()
            thread.join(4)
            if failures:
                raise failures[0]
            if thread.is_alive():
                raise SystemExit("DNS fixture failed to stop")


def dns(path,tmp):
    def check(mode,name,expected,port="8000",wrapper=(),files=None):
        args=[*wrapper,path.absolute(),mode,name,port]
        limit=(lambda: setrlimit(RLIMIT_NOFILE,(files,files))) if files else None
        p=invoke(args,cwd=tmp,capture_output=True,timeout=6,preexec_fn=limit)
        if isinstance(expected,int):
            ok=p.returncode==2 and not p.stdout and p.stderr.startswith(f"{expected} ".encode())
        else:
            ok=not p.returncode and not p.stderr and p.stdout==expected.encode()
        if not ok:
            raise SystemExit(f"{path} {mode} {name} expected {expected!r}, got {p.returncode} {p.stdout!r} {p.stderr!r}")

    cfg=tmp/"resolv.conf"
    with server() as (endpoint,events):
        conf=f"nameserver {endpoint}\noptions attempts:1 timeout:1\n"
        cfg.write_text(conf)
        check("4","alias.test","192.0.2.8 8000 server.test\n","www")
        check("4","192.0.2.4","192.0.2.4 8000 192.0.2.4\n")
        check("4","x"*64+".test",-2)
        check("4","a..test",-2)
        check("4",MAX_NAME+"x",-2)
        check("4",MAX_NAME+"xx",-2)
        if events:
            raise SystemExit(f"unexpected DNS query {events}")
        host="192.0.2.44 8000 host.test\n"
        check("any","host.test","2001:db8::44 8000 host.test\n"+host)
        check("4","alias-dns.test",-2)
        check("4","follow.test",host)
        check("4","noise.test","192.0.2.44 8000 noise.test\n")
        check("4","multi.test","192.0.2.44 8000 multi.test\n192.0.2.69 8000 multi.test\n")
        for addr in ("192.0.2.44","2001:db8::44"):
            check("reverse",addr,"host.test web -\n")
        check("reverse","192.0.2.99",-2)
        check("4","large.test","192.0.2.44 8000 large.test\n")
        if events[-2:]!=[("large.test",1,False),("large.test",1,True)]:
            raise SystemExit("missing TCP fallback")
        check("4","short.test",-3)
        for bad in ("badlen","cycle","outside","loop","extra"):
            check("4",bad+".test",-4)
        check("4","empty.test",-2)
        check("4","foreign.test",-2)
        check("4","later.test",-3)
        start=monotonic()
        check("4","silent.test",-3)
        if monotonic()-start<0.95:
            raise SystemExit("DNS timeout returned early")
        cfg.write_text(f"nameserver {endpoint}\noptions attempts:2 timeout:1\n")
        check("4","retry.test","192.0.2.44 8000 retry.test\n")
        if events.count(("retry.test",1,False))!=2:
            raise SystemExit("missing retry")
        cfg.write_text(conf+"search office.test\n")
        check("4","local","192.0.2.44 8000 local.office.test\n")
        check("4","local.",-2)
        cfg.write_text(conf+"options ndots:2\n")
        check("4","host.test",host)
        cfg.write_text(conf+"search office.test\noptions ndots:2\n")
        check("4","host.test",host)
        if events[-2:]!=[("host.test.office.test",1,False),("host.test",1,False)]:
            raise SystemExit("ndots search order")
        cfg.write_text(conf+"options use-vc\n")
        check("4","host.test",host)
        if events[-1]!=("host.test",1,True):
            raise SystemExit("use-vc did not use TCP")
        check("4","full.test","".join(f"192.0.2.{i} 8000 full.test\n" for i in range(1,49)))
        cfg.write_text(conf)
        for name in (MAX_NAME+".","maxalias.test"):
            check("4",name,f"192.0.2.44 8000 {MAX_NAME}\n")
        check("4","glue.test",-2)
        for bad in ("authority","addition","zero","multiple","cycle2"):
            check("4",bad+".test",-4)
        if sum(name in ("cycle2.test","chain.test") for name,_,_ in events)!=9:
            raise SystemExit("unexpected cross-message alias limit")
        v4="192.0.2.44 8000 {}\n".format
        v6="2001:db8::44 8000 {}\n".format
        for name in ("norefused.test","nonotimp.test","nojunk.test","v4only.test","drop.test"):
            check("any",name,v4(name))
        check("any","no4.test",v6("no4.test"))
        # Both questions are on the way before the first answer, and one
        # deadline covers both.
        for name in ("pair.test","mixed.test","halftcp.test","large.test"):
            check("any",name,v6(name)+v4(name))
        if sorted(events[-4:])!=[("large.test",k,t) for k in (1,28) for t in (False,True)]:
            raise SystemExit("unexpected TCP fallback for two questions")
        start=monotonic()
        check("any","silent.test",-3)
        if not 0.95<monotonic()-start<1.9:
            raise SystemExit("A and AAAA do not share one deadline")
        # With a single free descriptor the questions take turns.
        check("any","host.test",v6("host.test")+v4("host.test"),files=4)
        check("any","host.test",-11,files=3)
        # An SOA settles an alias without the other address type.
        for name,count in (("cname.test",2),("plain.test",3)):
            seen=len(events)
            check("any",name,v4("v4only.test"))
            if len(events)-seen!=count:
                raise SystemExit(f"unexpected questions for {name} {events[seen:]}")
        check("reverse","192.0.2.1","classless.test web -\n")
        for name in ("oddauth.test","oddadd.test","trail.test"):
            check("4",name,v4(name))
        for name in ("repeat.test","oddfollow.test"):
            check("4",name,host)
        for name in ("conflict.test","oddalias.test"):
            check("4",name,-4)
        check("reverse","192.0.2.2",-4)
        check("4","dotted.test",-4)
        cfg.write_text(conf+"search rf.test none.test\noptions ndots:5\n")
        check("4","host.test",host)
        check("4","absent.test",-4)
        # A temporary failure ends the search.
        cfg.write_text(conf+"search sf.test\noptions ndots:5\n")
        check("4","host.test",-3)
        for mode in (5,4,1,"junk"):
            with server(mode=mode) as (bad,refused):
                cfg.write_text(f"nameserver {bad}\n"+conf)
                check("4","host.test",host)
                check("any","host.test",v6("host.test")+host)
                if sorted(refused)!=sorted([("host.test",1,False)]*2+[("host.test",28,False)]):
                    raise SystemExit(f"unexpected questions to a failing server {refused}")
                cfg.write_text(f"nameserver {bad}\noptions attempts:2 timeout:1\n")
                check("any","host.test",-4)
                with server(mode=2) as (later,_):
                    cfg.write_text(f"nameserver {bad}\nnameserver {later}\noptions attempts:1 timeout:1\n")
                    check("any","host.test",-3)
        cfg.write_text("nameserver [::1]:53\n"+conf)
        check("4","host.test",host,wrapper=[path.parent.absolute()/"deny","10"])
        # A block list of over 4 MiB must not hide the names around it.
        cfg.write_text(conf)
        (tmp/"hosts").write_text("127.0.0.1 localhost\n"+"0.0.0.0 blocked.example\n"*200000+"192.0.2.8 last.test\n")
        check("4","localhost","127.0.0.1 8000 localhost\n")
        check("4","last.test","192.0.2.8 8000 last.test\n")
        check("4","host.test",host)
        # Remove the hosts alias to exercise the compressed DNS alias.
        (tmp/"hosts").write_text("")
        check("4","alias.test",host)
    with server(AF_INET6) as (endpoint,events):
        cfg.write_text(f"nameserver {endpoint}\noptions attempts:1 timeout:1\n")
        check("4","host.test",host)
        if events!=[("host.test",1,False)]:
            raise SystemExit("unexpected IPv6 nameserver exchange")
        # A nameserver can name its zone. An unknown zone skips the line.
        for zone in ("lo","1"):
            cfg.write_text(f"nameserver {endpoint.replace(']',f'%{zone}]')}\noptions attempts:1 timeout:1\n")
            check("4","host.test",host)
        cfg.write_text(f"nameserver {endpoint.replace(']','%absent0]')}\nnameserver {endpoint}\noptions attempts:1 timeout:1\n")
        check("4","host.test",host)
        if events!=[("host.test",1,False)]*4:
            raise SystemExit("unexpected scoped nameserver exchange")


def numeric_rows():
    rng=Random(608)
    for i in range(2048):
        address=ip_address(rng.randbytes(16 if i%2 else 4))
        port=rng.randrange(65536)
        yield pack("!48s6sBB16sH",str(address).encode(),str(port).encode(),
                   AF_INET6 if i%2 else AF_INET,SOCK_STREAM if i%4<2 else SOCK_DGRAM,
                   address.packed,port)


def exercise(root,executable,run,suite=False):
    level="O2" if suite else root.name
    callers=[("npklibc","npkcee")] if suite else [
        ("npklibc","gcc"),("npklibc","clang"),("glibc","gcc"),("musl","gcc")]
    corpus=b"".join(numeric_rows())
    compile_c("tests/deny.c",root/"deny","glibc",level)
    for lib,cc in callers:
        with TemporaryDirectory(dir=root) as temp:
            tmp=Path(temp)
            files(tmp)
            cases=["netdb","resolve_numeric"]
            if lib=="npklibc":
                cases+=["lookup","resolve","dns_cancel"]
            for case in cases:
                path=root/f"{case}-{lib}-{cc}"
                directory="examples" if case=="resolve" else "tests"
                sources=[f"{directory}/{case}.c"]
                if case=="resolve":
                    compile_c(sources,path,lib,level,cc)
                    executable(path)
                    if run(path,"4","127.0.0.1","80",cwd=tmp)!=b"127.0.0.1 80 127.0.0.1\n":
                        raise SystemExit(f"{path} unexpected numeric demo output")
                    path=root/f"resolve-fixture-{lib}-{cc}"
                if case in ("lookup","resolve","dns_cancel"):
                    sources.append("tests/dbpaths.c")
                compile_c(sources,path,lib,level,cc,flags=["-DNPK"] if lib=="npklibc" else [])
                if lib=="npklibc":
                    executable(path)
                if case=="resolve":
                    dns(path,tmp)
                elif run(path,cwd=tmp,data=corpus if case=="resolve_numeric" else b""):
                    raise SystemExit(f"{path} unexpected output")
                print(f"{root} {lib} {cc} {case} passed",flush=True)

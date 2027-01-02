"""Compare name lookups with glibc and musl in a private user, mount and network namespace.

Inside it only loopback exists, /etc is a folder of this test and port 53 is free, so all
three libraries read the same files and ask the same DNS server."""
from contextlib import ExitStack
from pathlib import Path
import socket
from subprocess import run as invoke
import sys
from tempfile import TemporaryDirectory

from cc import compile_c
import resolver_checks

DNS = "nameserver 127.0.0.1\noptions timeout:1 attempts:1\n"
TWO = "nameserver 127.0.0.2\n"+DNS
HOSTS = "127.0.0.1 localhost\n::1 localhost\n10.1.1.1 canon.test\n10.1.1.2 www.example.test\n10.1.1.3 box.local.test\n"
SERVICES = "http 80/tcp www\nonly 99/sctp alone\nonly 98/tcp\n"
NETWORKS = "loopback 127.0.0.0\nshort 10\n"
FILES = {"hosts": HOSTS, "services": SERVICES, "networks": NETWORKS, "resolv.conf": DNS,
         "host.conf": "multi on\n", "nsswitch.conf": "hosts: files dns\nservices: files\nnetworks: files\n"}
V4, V6 = "192.0.2.44/80/1/6", "2001:db8::44/80/1/6"
ALL, GLIBC, MUSL = ("glibc", "musl"), ("glibc",), ("musl",)

# Changed files, query, npklibc's answer and the libraries that agree.
# gai: node service family type protocol flags. gni: address flags.
CASES = (
    # A later nameserver answers after a refusal. 127.0.0.2 always refuses.
    ({"resolv.conf": TWO}, "gai host.test 80 2 1", "0 "+V4, ALL),
    # One usable address type is enough.
    ({}, "gai norefused.test 80 0 1", "0 "+V4, GLIBC),
    ({}, "gai nonotimp.test 80 0 1", "0 "+V4, GLIBC),
    ({}, "gai nojunk.test 80 0 1", "0 "+V4, ALL),
    ({}, "gai no4.test 80 0 1", "0 "+V6, GLIBC),
    ({}, "gai host.test 80 0 1", f"0 {V6} {V4}", ALL),
    # AI_ADDRCONFIG with nothing but loopback, and wildcard order.
    ({}, "gai 127.0.0.1 80 0 1 0 32", "0 127.0.0.1/80/1/6", ALL),
    ({}, "gai localhost 80 0 1 0 32", "0 ::1/80/1/6 127.0.0.1/80/1/6", ALL),
    ({}, "gai - 80 0 1 0 33", "0 0.0.0.0/80/1/6 ::/80/1/6", ALL),
    ({}, "gai - 80 0 1 0 1", "0 0.0.0.0/80/1/6 ::/80/1/6", ALL),
    # Labels outside the host name alphabet, padding and repeated aliases.
    ({}, "gni 192.0.2.1 8", "0 classless.test", ALL),
    ({}, "gai oddauth.test 80 2 1", "0 "+V4, ALL),
    ({}, "gai oddadd.test 80 2 1", "0 "+V4, ALL),
    ({}, "gai trail.test 80 2 1", "0 "+V4, ALL),
    ({}, "gai repeat.test 80 2 1 0 2", f"0 {V4} host.test", ALL),
    # Raw sockets, with names too.
    ({}, "gai 127.0.0.1 - 2 3 1", "0 127.0.0.1/0/3/1", ALL),
    ({}, "gai canon.test - 2 3", "0 10.1.1.1/0/3/0", ALL),
    ({}, "gai 127.0.0.1 - 2 0 1", "0 127.0.0.1/0/3/1", GLIBC),
    # A refused suffix does not hide the name itself.
    ({"resolv.conf": DNS+"search rf.test none.test\noptions ndots:5\n"}, "gai host.test 80 2 1", "0 "+V4, GLIBC),
    # The name exists without this address type: NO_DATA. Otherwise HOST_NOT_FOUND.
    ({}, "host v4only.test 10", "null 4", ALL),
    ({}, "host absent.test 2", "null 1", ALL),
    # Databases.
    ({}, "serv only sctp", "only 99/sctp alone", GLIBC),
    ({}, "port 99 sctp", "only 99/sctp alone", GLIBC),
    ({}, "serv only tcp", "only 98/tcp", GLIBC),
    ({}, "serv only udp", "null", ALL),
    ({}, "addr ::ffff:10.1.1.1", "canon.test 10/16 ::ffff:10.1.1.1", GLIBC),
    ({}, "addr 10.1.1.1", "canon.test 2/4 10.1.1.1", GLIBC),
    ({}, "net 0x7f000000 0", "loopback 7f000000", GLIBC),
    ({}, "net 0x7f000000 2", "loopback 7f000000", GLIBC),
    ({}, "net 10 2", "short a", ()),
    # Only the host's own domain is redundant. This host is box.local.test.
    ({}, "gni 10.1.1.2 4", "0 www.example.test", ALL),
    ({}, "gni 10.1.1.3 4", "0 box", GLIBC),
    ({"resolv.conf": DNS+"domain example.test\n"}, "gni 10.1.1.2 4", "0 www", ()),
    ({"hosts": "127.0.0.1 localhost\n"+"0.0.0.0 blocked.example\n"*200000+"10.1.1.4 last.test\n"},
     "gai last.test 80 2 1", "0 10.1.1.4/80/1/6", ALL),
    ({"hosts": "127.0.0.1 localhost\n"+"0.0.0.0 blocked.example\n"*200000}, "gai localhost 80 2 1", "0 127.0.0.1/80/1/6", ALL),
    # Enumeration. glibc reports IPv4 rows only, so leave IPv6 out.
    ({"hosts": "10.1.1.1 canon.test nick\n# note\nbad row\n10.1.1.2 www.example.test\n"}, "hosts",
     "canon.test 2/4 nick 10.1.1.1; www.example.test 2/4 10.1.1.2; canon.test 2/4 nick 10.1.1.1; "
     "canon.test 2/4 nick 10.1.1.1; www.example.test 2/4 10.1.1.2; ", GLIBC),
    ({"services": "http 80/tcp www\nonly 99/sctp\n"}, "servs",
     "http 80/tcp www; only 99/sctp; http 80/tcp www; http 80/tcp www; only 99/sctp; ", GLIBC),
    ({}, "links", "1:lo ", ALL),
)


def require(condition, message):
    if not condition:
        raise SystemExit(message)


def inside(root, folder):
    """Run as root of the new namespaces."""
    etc = folder/"etc"
    invoke(["ip", "link", "set", "lo", "up"], check=True)
    invoke(["mount", "--bind", etc, "/etc"], check=True)
    socket.sethostname("box.local.test")

    failures = []

    def ask(lib, query, wrapper=()):
        p = invoke([*wrapper, root/f"names-{lib}", query], capture_output=True, text=True, timeout=10)
        require(not p.returncode and not p.stderr, f"{root} {lib} {query}: exit {p.returncode} {p.stderr}")
        return p.stdout.rstrip("\n")

    def compare(query, expected, agree, wrapper=()):
        for lib in ("npklibc", *agree):
            actual = ask(lib, query, wrapper)
            if actual != expected:
                failures.append(f"{root.name} {lib} {query}: expected {expected!r}, got {actual!r}")

    with ExitStack() as servers:
        for host, mode in (("127.0.0.1", None), ("127.0.0.2", 5)):
            servers.enter_context(resolver_checks.server(socket.AF_INET, mode, host, 53))
        for changes, query, expected, agree in CASES:
            for name, text in (FILES | changes).items():
                (etc/name).write_text(text)
            compare(query, expected, agree)
        for name, text in FILES.items():
            (etc/name).write_text(text)
        # Neither netlink nor IPv6 is certain inside a sandbox.
        deny = root/"deny"
        compare("gai 127.0.0.1 80 0 1 0 32", "0 127.0.0.1/80/1/6", ALL, [deny, str(int(socket.AF_NETLINK))])
        (etc/"resolv.conf").write_text("nameserver ::1\n"+DNS)
        compare("gai host.test 80 2 1", "0 "+V4, MUSL, [deny, str(int(socket.AF_INET6))])
        # A link-local nameserver needs its zone.
        scoped = ["fe80::53/64", "dev", "lo"]
        invoke(["ip", "addr", "add", *scoped, "nodad"], check=True)
        with resolver_checks.server(socket.AF_INET6, None, "fe80::53%lo", 53) as (_, events):
            (etc/"resolv.conf").write_text("nameserver fe80::53%lo\noptions timeout:1 attempts:1\n")
            compare("gai host.test 80 2 1", "0 "+V4, ALL)
            if len(events) != 3:
                failures.append(f"{root.name} link-local nameserver received {events}")
        invoke(["ip", "addr", "del", *scoped], check=True)
        # With an outside IPv4 address the flag drops IPv6.
        (etc/"resolv.conf").write_text(DNS)
        for cmd in (["ip", "link", "add", "out0", "type", "dummy"], ["ip", "addr", "add", "10.9.9.9/24", "dev", "out0"],
                    ["sysctl", "-qw", "net.ipv6.conf.out0.disable_ipv6=1"], ["ip", "link", "set", "out0", "up"]):
            invoke(cmd, check=True)
        compare("gai host.test 80 0 1 0 32", "0 "+V4, GLIBC)
        links = ask("npklibc", "links")
        invoke(["mount", "-t", "tmpfs", "none", "/proc"], check=True)
        compare("links", links, ALL)
        require(not failures, "\n".join(failures))
        require("out0" in links and "lo" in links, f"{root} unexpected interfaces {links}")


def enter():
    """Hosts that restrict unprivileged user namespaces may still allow sudo."""
    for cmd in (["unshare", "-rmnu"], ["sudo", "-n", "unshare", "-mnu"]):
        if not invoke([*cmd, "ip", "link", "set", "lo", "up"], capture_output=True).returncode:
            return cmd
    raise SystemExit("name comparisons need user, mount and network namespaces (unshare -rmnu or sudo)")


def exercise(root, executable):
    compile_c("tests/deny.c", root/"deny", "glibc", root.name)
    for lib in ("npklibc", "glibc", "musl"):
        path = root/f"names-{lib}"
        compile_c("tests/names.c", path, lib, root.name)
        if lib == "npklibc":
            executable(path)
    with TemporaryDirectory(dir=root) as temp:
        (Path(temp)/"etc").mkdir()
        p = invoke([*enter(), sys.executable, "-B", __file__, root.absolute(), Path(temp).absolute()])
        require(not p.returncode, f"{root} name comparisons failed")
    print(f"{root} {len(CASES)+5} name lookups matched glibc and musl where they agree", flush=True)


if __name__ == "__main__":
    inside(Path(sys.argv[1]), Path(sys.argv[2]))

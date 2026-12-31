# Building npklibc

A milestone is a program we can rebuild and run. A package is a reviewable change, small enough to test on its own. The [work list](work.md) gives prerequisite IDs and a test for each package. Start with the earliest ready item. A later independent item can move up when a real program or a Nitpick finding gives a reason. Record the reason and update its prerequisites. Run `python3 scripts/check-plan.py` after editing.

## Target and order

Start with statically linked ELF64 executables for the [System V AMD64 ABI](https://gitlab.com/x86-psABIs/x86-64-ABI) on x86-64 Linux, LP64, little endian, a baseline CPU and the C locale. Own the startup objects, headers and archive. The first compatibility promise we want to earn is **rebuilding C source**. Existing glibc-linked executables, glibc-private entry points and versioned symbols need a separate compatibility decision. Never install over the system library.

Build toward the full hosted [C17 and C23 library](https://www.open-std.org/jtc1/sc22/wg14/www/projects.html), including macros, data, types, required diagnostics and environment behavior. Track compiler-provided facilities jointly with npkcee. Layer in [POSIX.1-2024](https://pubs.opengroup.org/onlinepubs/9799919799/) in order of application demand. Tag GNU, BSD and Linux extensions explicitly. Keep profiles separate so a GNU addition cannot silently change a strict C build. Record optional annexes and withdrawn interfaces with a disposition before any completeness claim.

The [program sample](../research/README.md) explains why streams and allocation come early. A dependency may span milestones. Close each milestone only when all its rows pass, including the integration row.

| Stage | What becomes possible | Evidence to keep |
| --- | --- | --- |
| 0 | Start a C program, transform bytes and write output | Native and suite links, no host dependency, first differential and timing traces |
| 1 | Allocate, parse numbers and inspect the environment | Allocation model, failure injection, command-line filter |
| 2 | Process real files through streams | Echo and file-copy checks, QOI in memory and on disk |
| 3 | Format, scan and report errors | Format tables, xxHash and minigzip runs |
| 4 | Work with processes, files, time and signals | Child process harness, directory walker, compiler driver |
| 5 | Compute and exchange numbers and international text | Numerical reference results, locale and conversion corpora, Lua |
| 6 | Run concurrent and network programs | Synchronization histories, loopback tests and SQLite |
| 7 | Load shared objects and broaden system coverage | Relocation and loader transcripts, small shell and package builds |
| 8 | Audit full profiles and optimize for release | Published gap list, multi-machine measurements, reproducible sysroot |

## Contract for a change

1. Name the header, feature-test profile, symbols, behavior, layouts and standard sections. Document extensions, unspecified choices, thread/cancellation behavior and error ownership. A declaration with a dummy implementation earns no coverage.
2. Add a failing test first. Use a known answer or independent model as well as glibc and musl where applicable. Exercise returned values, modified memory, errno, external effects and boundary cases. For an implementation-defined choice, write down which answer we promise. Minimize any disagreement before changing the implementation.
3. Keep algorithms in Nitpick. Review each pointer crossing, callback, syscall, assembly block and IR adapter. Retain arithmetic, stack and bounds checks wherever the language supplies them. No imported libc source or link-time fallback. Require focused negative tests for changes to the boundary.
4. Build with and without optimization. Check headers alone and in different orders, defined and undefined symbols, independent C callers, repeatability and the relevant application. Archive data and reasoning for performance changes. Follow the [testing and findings procedure](../docs/testing.md).
5. Update the work list and [coverage](coverage.md). At each milestone inventory remaining declarations, distinguish missing, partial, compiler-supplied and verified, and keep unresolved Nitpick findings visible. Record the PR and tests that changed the status. A failed required test blocks that claim.

## Design decisions to revisit

- **C boundary.** Call Nitpick through narrowly typed wrappers, verify the emitted signatures at each build and hide implementation symbols. Avoid callbacks into unknown code while holding library locks. Add explicit ABI probes before variadic calls, aggregates, non-local returns or TLS. Interoperability with the ordinary Nitpick runtime is separate from building C programs.
- **Kernel boundary.** Keep Linux numbers, layouts and syscall conventions in the target layer. Translate a kernel error once. Leave partial transfers visible. Retry and buffering policy belong above that layer. Keep time, file offsets and pointer-size conversions explicit. Track the oldest tested kernel when a fallback matters.
- **Ownership.** Define lifetime of environment strings, stream buffers, directory records, resolver lists and per-thread storage before exposing them. Document allocation-free paths for startup, traps, memory primitives, signal handlers and allocation failure. Keep a dependency diagram for every new initialization step to catch recursion.
- **Evolution.** Keep target-specific facts out of algorithms. Revisit i386 once npkcee, assembler, linker, TLS, time64 and syscall tests can agree. Add other architectures only with a runnable ABI matrix. Prefer new test cases and an upstream reproducer to a silent local compiler workaround.

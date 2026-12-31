# How a C call reaches Nitpick

A C executable links our startup object, its own objects, then our archive. The C interface uses the [AMD64 System V ABI](https://gitlab.com/x86-psABIs/x86-64-ABI). The [pinned compiler](../.github/ci/pins.env) can emit standalone functions, but has no native in-process C interface. See the [compiler probe](../research/README.md).

## One function, two signatures

1. In [strings.npk](../src/strings.npk) the implementation of `strlen` accepts a wild byte pointer and returns a length. npkc emits a function returning a pair containing the length and an error code.
2. [abi.py](../scripts/abi.py) checks the actual declaration against a small, explicit signature table. It emits a C entry point in LLVM IR. Success returns just the value. An unexpected error on an infallible path traps. The three syscall adapters translate a failed Nitpick result into positive errno and a return value of -1. The memmove adapter passes one extra direction bit from an unsigned address comparison.
3. [build.sh](../scripts/build.sh) links the two IR modules, internalizes implementation details and keeps only reachable definitions. LLVM verifies them before code generation. The archive has one object per family and a small assembly object. Function sections allow the linker to discard unused routines. CI checks the exported names, dependencies and relocations back to memory routines.

Only integer and pointer signatures of these widths are covered. Test floating-point, aggregate, variadic and callback conventions before extending this table. Never link the compiler's own `npkrt.o` into a C executable. That object brings a different main contract, startup and three competing memory functions. It is used to build npkc and the standalone language probe.

## Entry and failure

[crt1.asm](../src/x86_64/crt1.asm) keeps the original argument and environment vectors on the kernel stack. It maps a separate 8 MiB read/write stack with an additional protected page below it. It installs a single initial thread record with `arch_prctl`. LLVM's split-stack checks use the word at FS+112, one page above the guard. The aligned call passes argc, argv and envp. Returning goes directly to `_Exit`. There is no cleanup or stream state yet.

[floor.asm](../src/x86_64/floor.asm) holds the syscall register shuffle, errno slot, most recent Nitpick site, exit and trap paths. The leaf routines fit within the stack reserve and carry the split-stack compatibility notes. Startup failure exits 126. A Nitpick trap or exhausted checked frame exits 125 without trying to allocate or write. These codes may also be returned by the application. A debugger can stop on `npk_trap`. Ordinary C stack frames have no Nitpick limit checks. A hardware fault still receives the kernel's normal signal handling.

## Limits of checking

- A C pointer carries no object size. C callers remain responsible for validity, lifetime, overlap and termination. A wild pointer crossing cannot prove these facts. The bounded memory operations use checked Nitpick slices over caller-supplied lengths. The pin limits a manufactured slice to 2^47 elements. Search operations that can terminate early inspect only the requested prefix.
- This is a single-thread static runtime. It owns FS and does not initialize ELF TLS, stack canaries, constructors or a dynamic linker. Use the documented freestanding caller flags and keep the startup object paired with its archive. Do not preload the objects into another libc process.
- Runtime checks in the emitted Nitpick IR stay enabled. Compiler checks do not establish safety of the assembly, the C caller or arbitrary C strings. The tests include a trap in an isolated process, page boundaries and the compiler's unoptimized path.

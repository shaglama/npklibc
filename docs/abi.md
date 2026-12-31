# How a C call reaches Nitpick

A C executable links our startup object, its own objects, then our archive. The C interface uses the [AMD64 System V ABI](https://gitlab.com/x86-psABIs/x86-64-ABI). The [pinned compiler](../.github/ci/pins.env) can emit standalone functions, but has no native in-process C interface. See the [compiler probe](../research/README.md).

## One function, two signatures

1. In [strings.npk](../src/strings.npk) the implementation of `strlen` accepts a wild byte pointer and returns a length. npkc emits a function returning a pair containing the length and an error code.
2. [abi.py](../scripts/abi.py) checks the actual declaration against a small, explicit signature table. It emits a C entry point in LLVM IR. Success returns just the value. An unexpected error on an infallible path traps. The descriptor and mapping adapters translate a failed Nitpick result into positive errno and a return value of -1. The memmove adapter passes one extra direction bit from an unsigned address comparison.
3. [build.sh](../scripts/build.sh) links the two IR modules, internalizes implementation details and keeps only reachable definitions. LLVM verifies them before code generation. The archive has one object per family and a small assembly object. Function sections allow the linker to discard unused routines. CI checks the exported names, dependencies and relocations back to memory routines.

The generated wrappers cover integer and pointer signatures. [util.ll](../src/x86_64/util.ll) also handles the two-register return of a pair of longs. The two fields of `div_t` fit in one register on this target. The sort and search adapters keep one comparison state per call on the stack. [order.npk](../src/order.npk) selects the addresses and does all data movement. Each adapter invokes the C comparator and passes its result back to Nitpick. A comparator may enter another sort. The build checks the layouts used by these adapters, the allocator, environment and exit lists against the pinned IR. Add probes before introducing other aggregate layouts, floating point or general-purpose varargs.

Never link the compiler's own `npkrt.o` into a C executable. That object brings a different main contract, startup and three competing memory functions. It is used to build npkc and the standalone language probe.

## Entry and failure

[crt1.asm](../src/x86_64/crt1.asm) keeps the original argument and environment vectors on the kernel stack. It verifies a 4 KiB page size from `AT_PAGESZ` in the auxiliary vector and maps a separate 8 MiB read/write stack with an additional protected page below it. It installs a single initial thread record with `arch_prctl`. LLVM's split-stack checks use the word at FS+112, one page above the guard. The aligned call passes argc, argv and envp. Returning calls `exit`. [finish.npk](../src/finish.npk) maintains separate lists of 64 normal and 64 quick handlers. Registration fails when full. [finish.ll](../src/x86_64/finish.ll) calls each popped function, flushes pending output on normal exit, then calls `_Exit`. Popping first avoids replay on nested exit, a local policy outside the portable C guarantees. Quick and immediate exits skip flushing. Assertions write directly to fd 2. Abort unblocks SIGABRT, signals the process and retries with the default disposition if needed.

[floor.asm](../src/x86_64/floor.asm) holds the syscall register shuffle, errno slot, most recent Nitpick site, exit and trap paths. The leaf routines fit within the stack reserve and carry the split-stack compatibility notes. Startup failure exits 126. A Nitpick trap or exhausted checked frame exits 125 without trying to allocate or write. These codes may also be returned by the application. A debugger can stop on `npk_trap`. Ordinary C stack frames have no Nitpick limit checks. A hardware fault still receives the kernel's normal signal handling.

## Allocation and ownership

The wrappers pass private zero-initialized state and an errno pointer to the functions that need them. Startup, immediate exits, traps and the allocator have no dependency on stdio or an initialized heap. [heap.npk](../src/heap.npk) calls the kernel directly for storage.

- Requests through 64 KiB with alignment at most 16 use 256 KiB arenas. Thirteen size classes hold free spans in partially occupied arenas. Adjacent free spans coalesce immediately. One completely empty arena stays mapped for reuse. Larger and over-aligned allocations use dedicated mappings. A failed growth preserves the old allocation. Shrinking keeps the storage until a later resize or free.
- A zero request is served as a minimal allocation when possible. `realloc(p, 0)` for non-null p frees and returns null in this implementation. Avoid it in portable code. `aligned_alloc` checks power-of-two alignment and a size multiple. `posix_memalign` also requires a pointer-size multiple for alignment and leaves errno and the output pointer untouched on failure.
- [env.npk](../src/env.npk) borrows inherited strings and `putenv` buffers. The caller keeps those buffers live while installed. `setenv` owns a copy and publishes it only after allocations succeed. Replacing a string checks for aliases in the remaining vector before freeing it. Copy a `getenv` result before mutating the environment if it must survive the mutation.
- `strtok`, `rand`, handlers, errno, the heap and the environment have process-wide state. Use `strtok_r` to interleave token streams. The repeatable generator is unsuitable for secrets.

## Files and streams

### Linux calls

[The assembly adapter](../src/x86_64/floor.asm) forwards only integer and pointer arguments for `open`, `openat` and `fcntl`. It clears the optional mode unless creation needs one and supplies zero for the supported no-argument getters. [io.npk](../src/io.npk) uses Linux syscalls and propagates their error identity to the C wrapper. [sys/stat.h](../include/sys/stat.h) uses the 144-byte LP64 layout, including three nanosecond timestamps. Other targets need their own layouts.

A library call may need to return a partial item count and also set errno. Nitpick treats Error as a nominal type. The syscall adapter saves the positive kernel error in a private 32-bit slot immediately after the public errno slot. [files.npk](../src/files.npk) reads that field only on a failed syscall. An internal terminal probe or successful cleanup can leave the public errno untouched. The adapter verifies the two-field layout. Both slots need per-thread storage before supporting threads.

### Stream state

[stdio.npk](../src/stdio.npk) manages a list of open streams. The three standard streams are static objects initialized by the ABI adapter. Each stream has a 176-byte private header, an inline 4 KiB buffer, and separate EOF and error indicators. [stream.npk](../src/stream.npk) handles transfer and positioning. The header layout is checked against the compiler's IR. No C caller sees the fields.

- Start modes with `r`, `w` or `a`. Optional modifiers are `b`, `+`, exclusive `x` with `w`, and the Linux close-on-exec extension `e`. A failed `fdopen` leaves the descriptor with the caller. A successful one takes responsibility for closing it. A null path with `freopen` requires compatible access on an existing descriptor. Reopening a memory stream is unsupported.
- Standard error starts unbuffered. Other descriptor streams check for a terminal on first use unless the caller chose buffering. Line-buffered output flushes through a newline and before an interactive input refill. Caller-provided buffers must remain valid until close. A failed buffered write retains the unwritten suffix for a retry. Always check the return value of `fflush` or `fclose` when a delayed error matters.
- A read can advance the kernel offset beyond the logical position. Relative seeks subtract unread bytes and pushback. Telling adds queued output or subtracts pending input. Closing a descriptor stream attempts to return unread bytes to a seekable file so a duplicate sees the correct offset. File offsets and byte-oriented `fpos_t` are signed 64-bit values.
- [extended.npk](../src/extended.npk) uses anonymous temporary files where supported and otherwise unlinks an exclusively created file. Fixed memory streams borrow the supplied region or free a private one on close. A growing memory stream transfers its allocation to the caller on successful close. Only use the published pointer and length after flushing or closing. A later write may move storage. Free both growing stream output and dynamic line buffers with `free`.

## Limits of checking

- A C pointer carries no object size. C callers remain responsible for validity, lifetime, overlap and termination. A wild pointer crossing cannot prove these facts. The bounded memory operations use checked Nitpick slices over caller-supplied lengths. The pin limits a manufactured slice to 2^47 elements. Search operations that can terminate early inspect only the requested prefix.
- This is a single-thread static runtime. It owns FS and does not initialize ELF TLS, stack canaries, constructors or a dynamic linker. Use the documented freestanding caller flags and keep the startup object paired with its archive. Do not preload the objects into another libc process.
- Runtime checks in the emitted Nitpick IR stay enabled. Compiler checks do not establish safety of the assembly, the C caller or arbitrary C strings. The tests include a trap in an isolated process, page boundaries and the compiler's unoptimized path.

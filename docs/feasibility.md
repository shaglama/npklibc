# Multi-Target and Binary Compatibility Feasibility Record

Package 807 evaluates adding secondary Linux targets (`i386`, `time64`, `x32`, `aarch64`, `riscv64`) and ELF binary compatibility with existing `glibc` and `musl` executables. Every claim below is backed by runnable probes in [tests/abi_probes.c](../tests/abi_probes.c), [tests/bincompat_probe.c](../tests/bincompat_probe.c) and [tests/abi_feasibility.py](../tests/abi_feasibility.py), executed on every CI run (with live six-tool sister probes in [scripts/suite.sh](../scripts/suite.sh)).

## Executive summary

| ABI / Compatibility Track | Verdict | Primary Blocker(s) | Estimated Port Cost | Ongoing Maintenance |
| --- | --- | --- | --- | --- |
| **1. `i386` (ILP32 Linux x86)** | **Defer — blocked by `npkc`, `npkld`, `npkdebug`** | Pinned `npkc` emits LP64 x86-64 IR only; `npkld` (`NPKLD-CLI-003`/`NPKLD-ELF-002`) and `npkdebug` are `ELF64` x86-64 only; 551 x86-64 `sys(...)` sites and 47 LP64 headers | High (~4–6k LoC target layer + header split + syscall abstraction) | +60–80% CI time; dual 32/64 ABI matrix |
| **2. `time64` (64-bit `time_t` on 32-bit)** | **Mandatory policy if `i386` is ever added** | Requires Linux 5.1+ `*_time64` syscalls (`403..422`) and `statx` across 24 affected syscalls (74 sites); never ship a new `time32` ABI | Low incremental cost on top of `i386` (saves dual ABI) | Low once single `time64`-only 32-bit ABI is chosen |
| **3. `x32` (`x86_64-linux-gnux32`)** | **Do not pursue** | `npkc`, `npkcee`, `npkld`, `npkdebug` lack `x32`; niche Linux userland; still requires full ILP32 header/pointer/ELF32 split | High (nearly full `i386` ILP32 refactor) for tiny ecosystem | High relative to user demand |
| **4. `aarch64` (LP64 ARM64 Linux)** | **Best candidate for a second architecture (blocked on `npkc` + split-stack)** | Pinned `npkc` is x86-64 only; **LLVM 20 `llc` silently omits `"split-stack"` checks on AArch64**; `npkcee`/`npkasm`/`npkld`/`npkdebug` are x86-only; IEEE `binary128` `long double`; 26 legacy x86-64 syscalls absent in `asm-generic` | Very High (~6–9k LoC target/math/SIMD/loader + `npkc` backend) | +100% CI cost (ARM64 runner or QEMU user-mode) |
| **5. `riscv64` (LP64 RISC-V Linux)** | **Defer behind `aarch64`** | Same `npkc`, LLVM `"split-stack"` omission, sister-tool, `binary128`, Variant I TLS and `asm-generic` blockers as `aarch64`, plus weaker CI hardware availability | Very High (shared LP64/`asm-generic`/`binary128` lift with `aarch64`, plus RV64 asm/relocs) | +100% CI cost (QEMU user-mode emulation) |
| **6. `glibc` binary compat (`libc.so.6`)** | **Reject drop-in replacement; keep source-rebuild contract** | 12 of 30 core public structs differ in size/alignment; 3,123 versioned exports across 42 `GLIBC_*` tags; 65 `IFUNC`s; 779 `__*`/`_IO_*`/`*_chk` hooks; incompatible `FS` TCB; `R_X86_64_COPY`/`IRELATIVE` | Prohibitive (>20k LoC + permanent ABI lock-in) | Extreme (tracks every glibc private ABI revision) |
| **7. `musl` binary compat (`ld-musl-x86_64.so.1`)** | **Reject drop-in replacement; keep source-rebuild contract** | Same 12 of 30 differing public structs (`pthread_*`, `sem_t`, `jmp_buf`, `sigset_t`, `sigaction`, `termios`, `regex_t`, `aiocb`), incompatible `FILE`/`FS` internals and combined libc+loader ELF model | High (~5–8k LoC layout rewrite breaking npklibc's own ABI) | High (surrenders npklibc's private runtime invariants) |

**Strategic conclusion.** npklibc's shipped contract—**source-level rebuilds targeting `x86_64-linux-npk` with zero host-libc linkage**—remains the right scope for `0.8.0` and `1.0`. Before opening any second architecture, the project should first factor x86-64 syscall numbers out of the 47 `.npk` modules into a target table and wait for upstream `npkc` multi-target codegen (and a non-`split-stack` stack-exhaustion mechanism for AArch64/RISC-V).

## Toolchain readiness matrix

Measured directly against pinned `npkc` (`2ab8d2c4`), LLVM/Clang `20.1.8`, and read-only sister tool binaries (`npkcee`, `npkasm`, `npkar`, `npkld`, `npkmake`, `npkdebug`):

| Tool | `x86_64` | `i386` | `x32` | `aarch64` | `riscv64` | Verified Evidence |
| --- | :---: | :---: | :---: | :---: | :---: | --- |
| **`npkc` (pinned `2ab8d2c4`)** | Yes | **No** | **No** | **No** | **No** | Rejects `--target=*` (`unknown argument`); hardcodes `target triple = "x86_64-unknown-linux-gnu"`, LP64 datalayout, `i64` slices and `"split-stack"`. |
| **LLVM 20 `clang` / `llc` / `ld.lld`** | Yes | Yes | Yes | Partial* | Partial* | All 5 targets registered and emit valid code/ELF. **\*Critical gap:** `llc` `"split-stack"` emits `%fs:112`/`__morestack` (`x86_64`), `%gs:48`/`__morestack` (`i386`), `%fs:64`/`__morestack` (`x32`), but **silently omits** the stack-limit check on `aarch64` and `riscv64` (emitting only `.note.GNU-split-stack`). |
| **`npkcee`** | Yes | **Yes** (`-m32`) | No | No | No | `npkcee -m32 -S -emit-llvm` emits `target triple = "i386-unknown-linux-gnu"` (sister suite ABI-fuzzed against GCC). |
| **`npkasm`** | Yes (`elf64`) | **Yes** (`elf32`) | **Yes** (`elfx32`) | No | No | `npkasm -f elf32` emits valid `ELF32` `EM_386` objects; x86/x86-64 ISA only. |
| **`npkar`** | Yes | **Yes** | **Yes** | **Yes** | **Yes** | Format-agnostic archive tool; verified archiving `ELF32` `EM_386` members. |
| **`npkld`** | Yes | **No** | **No** | **No** | **No** | Rejects `-m elf_i386` (`NPKLD-CLI-003`) and `ELF32` inputs (`NPKLD-ELF-002`: `ei_class must be ELFCLASS64`). |
| **`npkmake`** | Yes | Yes | Yes | Yes | Yes | Architecture-independent build driver. |
| **`npkdebug`** | Yes | **No** | **No** | **No** | **No** | Explicitly refuses 32-bit binaries (`it's a program of 32 bits, and npkdebug debugs those of 64`) and non-`EM_X86_64` ELF files (`NPKDEBUG-FILE-002`). |

## Runnable cross-ABI layout probes

### Fundamental scalar, `long double`, `va_list` and split-stack matrix

Measured directly by compiling [tests/abi_probes.c](../tests/abi_probes.c) (`-DPROBE_SCALARS`) with pinned `clang 20.1.8 --target=<triple> -ffreestanding -nostdinc` and invoking `llc -mtriple=<triple>` on a `"split-stack"` function:

| Target Triple | Data Model | `ptr` / `long` | `long double` (`size` / `mant` / `align`) | `va_list` (`size` / `align`) | `alignof(long long)` | `char` Sign | TLS Variant | LLVM `"split-stack"` Check |
| --- | --- | ---: | --- | ---: | ---: | --- | --- | --- |
| `x86_64-unknown-linux-gnu` | LP64 | 8 / 8 | 16 B / 64-bit x87 / 16 | 24 / 8 | 8 | signed | Variant II (`%fs`) | **Yes** (`cmpq %fs:112`, `__morestack`) |
| `i386-unknown-linux-gnu` | ILP32 | 4 / 4 | 12 B / 64-bit x87 / 4 | 4 / 4 | **4** | signed | Variant II (`%gs`) | **Yes** (`cmpl %gs:48`, `__morestack`) |
| `x86_64-unknown-linux-gnux32` | ILP32 | 4 / 4 | 16 B / 64-bit x87 / 16 | 16 / 4 | 8 | signed | Variant II (`%fs`) | **Yes** (`cmpl %fs:64`, `__morestack`) |
| `aarch64-unknown-linux-gnu` | LP64 | 8 / 8 | 16 B / **113-bit binary128** / 16 | 32 / 8 | 8 | **unsigned** | Variant I (`tpidr_el0`) | **NO** (silently omitted!) |
| `riscv64-unknown-linux-gnu` | LP64 | 8 / 8 | 16 B / **113-bit binary128** / 16 | 8 / 8 | 8 | **unsigned** | Variant I (`tp`) | **NO** (silently omitted!) |

### Concrete breakages when compiling current `include/` across targets

Measured by compiling [tests/abi_probes.c](../tests/abi_probes.c) (`-DPROBE_HEADERS -Iinclude`) under all five targets:

| Target Triple | `sizeof(int64_t)` | `sizeof(time_t)` | `sizeof(struct stat)` | `sizeof(jmp_buf)` | `CHAR_MIN < 0` vs Real `char` | Observed Header Defect |
| --- | ---: | ---: | ---: | ---: | --- | --- |
| `x86_64-unknown-linux-gnu` | 8 | 8 | 144 | 88 | `1 == 1` (ok) | Shipped reference layout. |
| `i386-unknown-linux-gnu` | **4 (BROKEN)** | **4 (Y2038)** | **80 (BROKEN)** | **44 (wrong regs)** | `1 == 1` (ok) | `stdint.h` hardcodes `typedef long int64_t`; `time_t` overflows in 2038; `stat` matches neither i386 `stat64` (96 B) nor `statx` (256 B). |
| `x86_64-unknown-linux-gnux32` | **4 (BROKEN)** | **4 (WRONG)** | **80 (BROKEN)** | **44 (wrong regs)** | `1 == 1` (ok) | Same `long`-vs-`long long` ILP32 breakage; x32 kernel uses 64-bit `time_t`/`off_t` and 64-bit registers in `jmp_buf`. |
| `aarch64-unknown-linux-gnu` | 8 | 8 | **144 (WRONG)** | **88 (TOO SMALL)** | `0 == 0` (ok) | `limits.h` already tracks `__CHAR_UNSIGNED__`, but `sys/stat.h` uses x86-64's 144 B layout (not `asm-generic` 128 B with swapped `st_mode`/`st_nlink`), `jmp_buf` needs ≥176 B (`x19–x30`, `sp`, `d8–d15`) + sigmask, and `long double` is IEEE binary128. |
| `riscv64-unknown-linux-gnu` | 8 | 8 | **144 (WRONG)** | **88 (TOO SMALL)** | `0 == 0` (ok) | Same `asm-generic` `struct stat` (128 B) mismatch; `jmp_buf` needs ≥208 B (`ra`, `sp`, `s0–s11`, `fs0–fs11`) + sigmask; `long double` is IEEE binary128. |

## Target evaluations

### 1. i386 (ILP32, Linux 32-bit x86)

- **Verdict:** **Defer** until `npkc`, `npkld` and `npkdebug` support 32-bit `ELF32` `EM_386` targets. Among non-x86-64 targets, `i386` has the closest sister-tool support (`npkcee -m32`, `npkasm -f elf32`, `npkar`) and retains hardware x87 80-bit `long double` and LLVM `"split-stack"`, but is hard-blocked today by `npkc` emitting LP64 x86-64 IR only.
- **Tool gaps:**
  - `npkc` has no `--target` option and hardcodes `x86_64-unknown-linux-gnu`, 64-bit pointers, 64-bit slice headers (`{ ptr, i64, i64 }`), and `x86_64` `sys(...)` lowering (`syscall` vs `int 0x80` / `__kernel_vsyscall` via `AT_SYSINFO`).
  - `npkld` rejects `-m elf_i386` (`NPKLD-CLI-003`) and `ELF32` objects (`NPKLD-ELF-002`).
  - `npkdebug` rejects `ELF32` `EM_386` executables.
  - `npkcee` (`-m32`), `npkasm` (`-f elf32`), `npkar`, `npkmake` and LLVM 20 (`clang`/`llc`/`ld.lld`) already work for `i386`.
- **Layout probes:** `ptr=4`, `long=4`, `long double=12 B` (align 4, 64-bit x87 mantissa—vs 16 B align 16 on x86-64), `va_list=4 B` (simple stack pointer instead of 24-byte SysV `reg_save_area`), `alignof(long long)=4` (affects struct padding for every 64-bit field!), TLS via `%gs` + `set_thread_area` (not `arch_prctl`), LLVM split-stack limit at **`%gs:48`** (4 bytes, not `%fs:112`). Under current `include/`, `sizeof(int64_t)` collapses to 4 bytes.
- **Maintenance cost:** Requires splitting `include/bits/` into arch-specific headers (~47 headers touched), rewriting `src/x86_64/` (`5,846` lines across 19 files: startup, `int 0x80`/vDSO syscalls, `setjmp`, `fenv`, `thread_entry`, 32-bit `R_386_*` relocations in `relocate.npk`/`loader.npk`/`ld_bind.npk`, `bytes_simd.ll`/`strings_simd.ll` without 64-bit GPRs), replacing `int64` pointer/address casts across `heap.npk`/`tls.npk`/`modules.npk`/`stdio.npk`, abstracting all 551 `sys(...)` call sites for i386 syscall numbers (`read=3`, `write=4`, `socketcall`/direct socket syscalls, `mmap2` page-shifted offsets, `pread64`/`pwrite64` 32-bit register-pair splits), and adding an `i386` CI matrix leg (+60–80% CI runtime).
- **Revisit criteria:** (1) `npkc` supports `--target=i386-unknown-linux-gnu` with 32-bit pointers and `int 0x80`/vDSO `sys(...)`; (2) `npkld` links `ELF32` static/PIE/shared images; (3) `npklibc` extracts syscall numbers into a target table; (4) `i386` adopts `time64`-only from day one.

### 2. time64 (Y2038-safe 64-bit time_t on 32-bit targets)

- **Verdict:** **Mandatory design rule for any future 32-bit ABI; zero changes needed on x86-64.** x86-64 Linux already uses signed 64-bit `time_t` (`sizeof(time_t) == 8`), verified through year 1999 and across the 2038 boundary in [tests/calendar.c](../tests/calendar.c) and [tests/lua_io.lua](../tests/lua_io.lua). If `i386` (or any 32-bit target) is added later, it must be **`time64`-only** (requiring Linux ≥5.1, matching musl 1.2+), never shipping a legacy 32-bit `time_t` ABI.
- **Tool gaps:** No compiler/linker gaps beyond the underlying 32-bit target; requires Linux ≥5.1 kernel support (standard on Ubuntu 24.04's Linux 6.8+ and local Linux 7.0 kernels) for the `403..422` `*_time64` syscalls and `statx` (383).
- **Layout probes:** On `i386`, `sizeof(long long) == 8` with `alignof(long long) == 4`, so `typedef long long time_t;` gives 64-bit timestamps with 16-byte `struct timespec` (padded to match kernel `struct __kernel_timespec`), avoiding the 4-byte `sizeof(time_t)` overflow exposed by `tests/abi_probes.c` under current `include/bits/types.h`.
- **Maintenance cost:** Our codebase audit found **24 `time64`-affected syscalls across 74 `sys(...)` sites** in `src/*.npk` (`futex` 19 sites, `newfstatat` 12, `fstat` 6, `wait4` 6, `clock_gettime` 5, `nanosleep` 3, `clock_getres`/`rt_sigtimedwait`/`mq_timedsend`/`mq_timedreceive`/`utimensat` 2 each, plus `select`, `setitimer`, `gettimeofday`, `getrusage`, `utime`, `time`, `semtimedop`, `clock_nanosleep`, `utimes`, `waitid`, `pselect6`, `ppoll`, `recvmmsg`). Choosing `time64`-only eliminates dual `time32`/`time64` symbol-redirect macros (like glibc's `_TIME_BITS=64` double-symbol maintenance burden) and keeps a single clean syscall path per 32-bit target.
- **Revisit criteria:** Automatically activated together with any future 32-bit target (`i386`, `arm`, `riscv32`); enforce Linux ≥5.1 minimum kernel and reject `sizeof(time_t) < 8` at compile time via `_Static_assert`.

### 3. x32 (x86_64-linux-gnux32)

- **Verdict:** **Do not pursue.** `x32` combines 64-bit x86-64 registers with 32-bit pointers (`ILP32` + `ELF32`), requiring nearly the full ILP32 pointer/header/ELF32 refactoring of `i386` while lacking support in `npkc`, `npkcee`, `npkld` and `npkdebug`, and having minimal ecosystem demand compared to `i386` or `aarch64`.
- **Tool gaps:** `npkc`, `npkcee`, `npkld` and `npkdebug` do not support `x32`; only `npkasm -f elfx32` and LLVM 20 (`clang`/`llc`/`ld.lld`) support it.
- **Layout probes:** `ptr=4`, `long=4`, `long double=16 B` (align 16, 64-bit x87), `va_list=16 B` (align 4), `alignof(long long)=8`, LLVM split-stack at **`%fs:64`** (4 bytes). Syscall numbers use the `0x40000000` (`__X32_SYSCALL_BIT`) offset with custom `ioctl`/compat structs. Under current `include/`, `int64_t` and `time_t` both collapse to 4 bytes.
- **Maintenance cost:** Nearly identical refactoring cost to `i386` (`ELF32` loader, ILP32 headers, pointer-width cleanup, distinct x32 syscall bit and `siginfo`/`rusage`/`stat` layouts) with no sister-compiler (`npkcee`) consumer.
- **Revisit criteria:** Only reconsider if both `npkc` and `npkcee` explicitly add `x32` support for a concrete workload.

### 4. aarch64 (LP64 ARM64 Linux)

- **Verdict:** **Best candidate for a second architecture once `npkc` adds multi-target codegen and replaces LLVM `"split-stack"`.** Because `aarch64` is LP64 (64-bit `void*`, `long`, `size_t`, `time_t`, `off_t`, `ELF64`), most of npklibc's 22,203 lines of Nitpick algorithms (`heap`, `stdio`, `regex`, `iconv`, `resolver`, `loader` data structures, `calendar`) transfer with far fewer pointer-width edits than `i386`—but three deep architectural gaps block it today.
- **Tool gaps:**
  - `npkc` emits x86-64 IR only.
  - **Critical LLVM 20 finding:** `llc -mtriple=aarch64-unknown-linux-gnu` **silently ignores `"split-stack"`** (emitting `.note.GNU-split-stack` with **zero** stack-limit check and **zero** `__morestack` call). Nitpick's `StackExhausted` guarantee (`D-305`) must move to an alternative mechanism on AArch64 (e.g., `"probe-stack"="inline-asm"` plus guard pages, or explicit compiler-emitted limit checks against `tpidr_el0`).
  - None of `npkcee`, `npkasm`, `npkld` or `npkdebug` support `aarch64` (only `npkar`, `npkmake` and LLVM 20 do).
- **Layout probes:** `ptr=8`, `long=8`, `va_list=32 B` (`struct __va_list` with separate GP/VR save pointers—completely different from x86-64's 24-byte `reg_save_area`), **`char` is unsigned** (already handled by `include/limits.h`, verified `0 == 0`!), **IEEE `binary128` 113-bit `long double`** (incompatible with npklibc's 80-bit x87 `src/binary.npk`, `src/math.npk`, `src/real_input.npk`, `src/real_output.npk`, `src/trans.npk`, `src/advanced.npk` and `src/x86_64/fenv.asm`!), **Variant I TLS** (`tpidr_el0` points *below* static TLS blocks with a 16-byte TCB header instead of Variant II negative offsets), `asm-generic` 128-byte `struct stat` (swapped `st_mode`/`st_nlink`), and ≥176-byte `jmp_buf`.
- **Maintenance cost:** Requires (a) replacing 26 legacy x86-64-only syscalls (61 `sys(...)` sites: `open`, `fstat`, `poll`, `access`, `pipe`, `select`, `dup2`, `pause`, `alarm`, `fork`, `rename`, `mkdir`, `rmdir`, `link`, `unlink`, `symlink`, `readlink`, `chmod`, `chown`, `lchown`, `utime`, `mknod`, `time`, `epoll_create`, `epoll_wait`, `utimes`) with `asm-generic` equivalents (`openat`, `fstatat`, `ppoll`, `faccessat`, `pipe2`, `pselect6`, `dup3`, `clone`, etc.) plus abstracting all 551 `sys(...)` numbers; (b) implementing IEEE `binary128` software/hardware `long double` across math, `strtold`, `printf`/`scanf` and `fenv` (`fpcr`/`fpsr`); (c) writing `src/aarch64/` startup, `svc #0` syscalls, `setjmp`, `clone`, NEON/SVE byte/string dispatch, `R_AARCH64_*` relocations and Variant I TLS in `tls.npk`/`loader.npk`/`ld_bind.npk`; (d) adding `ubuntu-24.04-arm` CI runners (roughly 2× total CI compute).
- **Revisit criteria:** (1) `npkc` supports `--target=aarch64-unknown-linux-gnu` with a verified non-`split-stack` stack-overflow trap; (2) `npklibc` migrates its 26 legacy syscalls to `asm-generic` first (which also cleans up x86-64!); (3) `binary128` math/I/O oracle plan is approved against MPFR/MPC.

### 5. riscv64 (LP64 RISC-V Linux)

- **Verdict:** **Defer behind `aarch64`.** Shares the exact LP64, `asm-generic`, IEEE `binary128`, Variant I TLS, unsigned `char`, and LLVM `"split-stack"` omission profile of `aarch64`, with an even simpler `va_list` (`void *`, 8 bytes) and cleaner instruction set—so once `aarch64` forces the `asm-generic` syscall table, Variant I TLS, `binary128` math and non-`split-stack` compiler support, `riscv64` becomes a modest incremental port.
- **Tool gaps:** Identical blockers to `aarch64` (`npkc`, LLVM 20 silent `"split-stack"` omission, `npkcee`/`npkasm`/`npkld`/`npkdebug`), plus no native GitHub-hosted `riscv64` CI runners (requires `qemu-user-static` for CI).
- **Layout probes:** `ptr=8`, `long=8`, `long double=16 B` (**113-bit IEEE binary128**, align 16), `va_list=8 B` (align 8), `alignof(long long)=8`, **`char` unsigned**, Variant I TLS (`tp`, note RISC-V places `tp` *at* the start of static TLS with TCB immediately *below* `tp`, a subtle offset difference from AArch64!), `asm-generic` 128-byte `struct stat`, and ≥208-byte `jmp_buf` (`ra`, `sp`, `s0–s11`, `fs0–fs11`).
- **Maintenance cost:** Very high standalone (~6–8k LoC), dropping to moderate (~2–3k LoC: `src/riscv64/` `ecall` asm, `fcsr` `fenv`, `R_RISCV_*` relocations, RVV/scalar SIMD, `jmp_buf`) *after* `aarch64` establishes the LP64/`asm-generic`/`binary128`/Variant I abstractions; CI via QEMU adds ~3–5× per-test wall-clock overhead.
- **Revisit criteria:** Revisit only after `aarch64` lands cleanly and `npkc` adds `--target=riscv64-unknown-linux-gnu`.

## Binary compatibility evaluation

### Empirical struct layout diff on x86-64 (`npklibc` vs `glibc` vs `musl`)

Measured by compiling and running [tests/bincompat_probe.c](../tests/bincompat_probe.c) against `npklibc`, `glibc` (`2.43` locally / `2.39` CI) and `musl` (`1.2.5`). **18 of 30** core public types match in size and alignment (mostly Linux kernel UAPI types), while **12 of 30 differ from BOTH glibc and musl**:

| Type | `npklibc` (`size/align`) | `glibc` (`size/align`) | `musl` (`size/align`) | Compatibility Status |
| --- | ---: | ---: | ---: | --- |
| `pthread_cond_t` | **32 / 8** | 48 / 8 | 48 / 8 | **Incompatible (diff both)** |
| `pthread_rwlock_t` | **8 / 4** | 56 / 8 | 56 / 8 | **Incompatible (diff both)** |
| `pthread_barrier_t` | **16 / 4** | 32 / 8 | 32 / 8 | **Incompatible (diff both)** |
| `pthread_attr_t` | **40 / 8** | 56 / 8 | 56 / 8 | **Incompatible (diff both)** |
| `sem_t` | **16 / 8** | 32 / 8 | 32 / 4 | **Incompatible (diff both)** |
| `jmp_buf` / `sigjmp_buf` | **88 / 8** | 200 / 8 | 200 / 8 | **Incompatible (diff both)** |
| `sigset_t` | **8 / 8** | 128 / 8 | 128 / 8 | **Incompatible (diff both)** |
| `struct sigaction` | **32 / 8** | 152 / 8 | 152 / 8 | **Incompatible (diff both)** |
| `struct termios` | **36 / 4** | 60 / 4 | 60 / 4 | **Incompatible (diff both)** |
| `regex_t` | **32 / 8** | 64 / 8 | 64 / 8 | **Incompatible (diff both)** |
| `struct aiocb` | **144 / 8** | 168 / 8 | 168 / 8 | **Incompatible (diff both)** |
| `pthread_mutex_t` | 40 / 8 | 40 / 8 | 40 / 8 | Same size, **incompatible internal futex word & initializer encoding** |
| `struct stat`, `statvfs`, `dirent`, `mq_attr`, `msghdr`, `timespec`, `tm`, `addrinfo`, `glob_t`, `wordexp_t`, `fpos_t`, `mbstate_t`, `fenv_t`, `lconv`, `div_t`, `pthread_mutexattr_t`, `pthread_condattr_t` | match | match | match | Size/alignment match (17 UAPI/standard types) |

### Dynamic ELF ABI comparison (`readelf --dyn-syms`)

| Library | `SONAME` | `PT_INTERP` | Defined Dyn Syms | Versioned Syms (`@*`) | Version Tags | `IFUNC`s | Private / `*_chk` Syms |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: |
| **glibc 2.43** | `libc.so.6` | `/lib64/ld-linux-x86-64.so.2` | 3,169 | **3,123** | **42** | **65** | **779** |
| **musl 1.2.5** | *(combined)* | `/lib/ld-musl-x86_64.so.1` | 1,654 | 0 | 0 | 0 | internal |
| **npklibc 0.8.0** | `libnpkc.so.1` | `<prefix>/.../ld-npk.so.1` | 1,379 | 0 | 0 | 0 | 66 |

### glibc binary compatibility (libc.so.6)

- **Verdict:** **Reject drop-in binary compatibility.** Keep npklibc strictly as a **rebuild-from-source** C library with its own `SONAME` (`libnpkc.so.1`) and interpreter (`ld-npk.so.1`).
- **Tool gaps:** `ld-npk.so.1` deliberately excludes `R_X86_64_COPY`, `R_X86_64_IRELATIVE` (`IFUNC`), `dl_iterate_phdr`, `RTLD_GLOBAL` interposition of libc symbols, `DT_AUDIT`, and `ld.so.cache`. Even a minimal dynamically linked glibc binary (`gcc -O2 examples/shout.c`) requires `PT_INTERP=/lib64/ld-linux-x86-64.so.2`, `__libc_start_main@GLIBC_2.34`, `__ctype_toupper_loc@GLIBC_2.3`, `__cxa_finalize@GLIBC_2.2.5`, `__errno_location@GLIBC_2.2.5`, `strlen@GLIBC_2.2.5` and `write@GLIBC_2.2.5`. Real system utilities (e.g., `/usr/bin/env`: 305 dynamic imports, 104 absent from `libnpkc.so.1`) additionally pull in FORTIFY `*_chk` wrappers, `_IO_2_1_{stdin,stdout,stderr}_`, `libgcc_s` unwinding via `dl_iterate_phdr`, and multi-version symbol aliases (`__isoc99_*`, `__isoc23_*`, `stat@GLIBC_2.33` vs `__xstat@GLIBC_2.2.5`).
- **Layout probes:** 12 of 30 core public structs fail binary layout compatibility outright; `FILE` (`216 B` private header + inline 4 KiB buffer vs glibc `_IO_FILE`), `pthread_mutex_t` internal fields, and `FS` thread-record layout (`FS+112` split-stack limit, `FS+432` `tcache` vs glibc `tcbhead_t`) are all fundamentally incompatible.
- **Maintenance cost:** Prohibitive (>20k LoC of version-script shims, FORTIFY `*_chk` entry points, `_IO_FILE` ABI emulation, `COPY`/`IFUNC` loader support, and permanent ABI freeze matching glibc's 42 version tags and 779 private/fortified entry points). Attempting drop-in compatibility would sacrifice npklibc's compact private `FILE`/mutex/TLS design and Nitpick safety checks.
- **Revisit criteria:** Never as a replacement for `libnpkc.so.1`. If running un-rebuilt glibc binaries is ever desired, build it as a separate opt-in compatibility shim layer (analogous to `gcompat`), never by warping npklibc's core ABI.

### musl binary compatibility (ld-musl-x86_64.so.1)

- **Verdict:** **Reject drop-in binary compatibility.** Although musl avoids GNU symbol versioning (`0` versioned exports, `0` `IFUNC`s), binary compatibility is still broken by the exact same 12 differing public struct layouts plus incompatible `FILE`, `pthread_mutex_t`, `__libc_start_main`, and combined libc+loader ELF architecture.
- **Tool gaps:** `ld-npk.so.1` and `libnpkc.so.1` are separate DSOs (not a single self-relocating `ld-musl-x86_64.so.1`), and `libnpkc.so.1` does not export musl's startup hook (`__libc_start_main`), internal `__stdout_FILE`/`__stdin_FILE` globals, or `R_X86_64_COPY` relocations.
- **Layout probes:** Same **12 of 30** incompatible public struct sizes/alignments as glibc (plus `sem_t` 16/8 vs musl 32/4, and incompatible internal `pthread_mutex_t`/`FILE`/`FS` layouts).
- **Maintenance cost:** Moderate-to-high (~5–8k LoC) purely to mimic musl's exact struct padding and private symbols, yielding no benefit over rebuilding C sources directly with `npk-cc` and [Package 806's relocatable sysroot](abi.md#versioned-sysroot-pkg-config-and-release-packaging).
- **Revisit criteria:** None planned; source compatibility with musl/POSIX applications (already proven on SQLite 3.50.4, Lua 5.4.7, dash 0.5.12, zlib 1.3.1, chibicc, xxHash and QOI) achieves the project's goal cleanly.

## Codebase coupling and maintenance cost

Exact target-coupling inventory measured across the repository at `0.8.0`:

| Layer | Files | Lines | Portability / Refactoring Scope |
| --- | ---: | ---: | --- |
| `src/*.npk` (Nitpick implementation) | 102 | 22,203 | Mostly portable logic, **except**: **551 `sys(...)` call sites across 47 files** using 184 raw x86-64 Linux syscall numbers (26 legacy x86-64-only syscalls across 61 sites absent from `asm-generic`; 24 `time64`-affected syscalls across 74 sites), 6 files touching `FS` thread-record layout, and x87 80-bit `long double` assumptions in math/float I/O. |
| `src/x86_64/*` (arch runtime & SIMD) | 19 | 5,846 | **100% target-specific**: 5 `.asm` files (907 lines: `crt1`, `floor`, `fenv`, `loader`, `thread_entry`), 12 `.ll` files (4,776 lines: `bytes_simd`, `strings_simd`, `core`, `io`, `pthreads`, `modules`, `tls`, `finish`, `util`, `va_probe`), 2 `.txt` tables (163 lines). |
| `include/**/*.h` (public & `bits/` headers) | 117 | 5,211 | **~47 headers** carry LP64/x86-64 assumptions (`stdint.h`, `bits/types.h`, `sys/stat.h`, `setjmp.h`, `signal.h`, `termios.h`, `sys/ioctl.h`, `fenv.h`, `float.h`, etc.) requiring `include/bits/<arch>/` layering for any non-x86-64 target. |
| `scripts/*.{py,sh}` (ABI wrappers & build) | 21 | 3,710 | `abi.py`, `math_abi.py`, `trans_abi.py`, `advanced_abi.py`, `shared_abi.py` and `build.sh` encode x86-64 SysV calling conventions, struct layouts, `FS` inline offsets and `-O2` target flags. |

**Recommended pre-port preparation (if a second target is approved later).** Before adding any second architecture, do two zero-risk cleanups on x86-64 first:
1. Extract raw syscall numbers from the 47 `.npk` files into `src/arch/x86_64/syscalls.npk` and replace the 26 legacy x86-64-only syscalls (61 sites) with their `asm-generic` equivalents (`openat`, `ppoll`, `pselect6`, `dup3`, `pipe2`, `faccessat`, `clone`, etc.) — all of which already exist on x86-64 Linux.
2. Separate `include/bits/arch/` for `types.h`, `stat.h`, `setjmp.h`, `fenv.h` and `signal.h` while keeping all 14 profile-isolation checks in [tests/profile_checks.py](../tests/profile_checks.py) green.

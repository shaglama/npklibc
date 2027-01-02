# Nitpick findings and first measurements

Run `scripts/bench.sh`. It writes seven raw samples after a warm-up to `build/bench/samples.csv`. The [initial samples](2026-12-30.csv) were taken in a KVM guest on a Xeon Gold 6146, CPU 0, Linux 7.0.0-56, GCC 15.2, LLVM 20.1.8, [Nitpick 2ab8d2c4](../.github/ci/pins.env), glibc 2.43 and musl 1.2.5. The figures below are medians in ns per call. Use them for triage on this machine. They do not predict application throughput.

## N01 — the string construction boundary

**Reproduced in the standalone runtime.** [concat.npk](concat.npk) uses the stock npkrt.o, without npklibc. It appends one byte to a borrowed prefix 10,000 times, checking length and suffix each time. A one-byte increase from 2,048 to 2,049 output bytes took about 6.2 times as long. The comparable lengths in the C byte tests showed no such step.

| Output length | Nitpick string_concat | npklibc strlen | npklibc memcpy at offset 0 |
| --- | ---: | ---: | ---: |
| 2,047 | 1,562 | 787 | 81 |
| 2,048 | 1,565 | 788 | 76 |
| 2,049 | 9,683 | 787 | 76 |

To count kernel calls separately from timing, run after the benchmark

```bash
for prefix in 2047 2048; do
    strace -c -e trace=mmap,munmap,mprotect build/bench/concat \
        "$(printf '%*s' "$prefix" '' | tr ' ' x)" >/dev/null
done
```

Across the entire process, mmap calls rose from 9 to 10,008 and munmap calls from 3 to 10,002. Both runs made 3 mprotect calls. The pin's [small allocation table](https://github.com/alternative-intelligence-cp/nitpick/blob/2ab8d2c4b258d516400371dc8211d513b915d3cf/runtime/npkrt.ll#L4907) ends at 2,048. This is consistent with a mapping per larger result. The test includes allocation, copying and dropping. It does not isolate each cost.

Retest after an allocator change. When the string builder becomes available, add a second experiment with repeated small appends into one output, compare every byte, count allocations and include finalization. Keep this single-concatenation control. Revisit any workaround only when the replacement passes both correctness and workload tests.

## N02 — first byte-loop costs

**Open performance work in npklibc.** [bytes.c](bytes.c) uses the same C harness with each set of headers and static library. The runner rotates library order between repetitions, measures hot buffers with a monotonic clock, observes the results, and uses a compiler barrier on each iteration. We discarded an early run in which a pure declaration allowed GCC to hoist strlen. With fortification and builtins disabled in the harness, disassembly confirmed calls inside the loops for all three builds.

| Function and size | npklibc | musl | glibc |
| --- | ---: | ---: | ---: |
| memcpy 8 | 2.89 | 8.70 | 2.36 |
| memcpy 64 | 5.31 | 8.72 | 2.08 |
| memcpy 2,048 | 76.20 | 24.16 | 21.95 |
| strlen 8 | 5.05 | 2.65 | 1.70 |
| strlen 2,048 | 787.79 | 134.59 | 14.03 |

The long scalar scan is the largest gap here. Inspect how npkc lowers the checked increment and how LLVM vectorizes known-length copies. Keep the no-overread tests and retain the small-input baseline. Recheck off this VM before adopting a CPU-specific path. These measurements alone do not diagnose a compiler defect.

## N03 — short-circuit Result guard

**Known compiler limitation, DEF-399.** The pinned compiler rejects both reads of `r.value` in the guarded form in [guard.npk](guard.npk) with NITPICK-TAINT-001. The first read is the right operand of `&&` after checking `!r.is_error`. The second is in the success branch. An early return on error compiles. This matches the upstream [decision log](https://github.com/alternative-intelligence-cp/nitpick/blob/2ab8d2c4b258d516400371dc8211d513b915d3cf/meta/roadmap/OPEN_DECISIONS.md) entry. The abort path in [finish.npk](../src/finish.npk) unwraps the result with a zero fallback and requires a positive process ID. Recheck both forms on a pin change before simplifying the guard.

```sh
mkdir -p build/probes
.tools/npk/npkc research/guard.npk --extra-picky=no-wildx -o build/probes/combined.ll
sed '/pub func:combined/,/^};/d' research/guard.npk >build/probes/guard.npk
.tools/npk/npkc build/probes/guard.npk --extra-picky=no-wildx -o build/probes/nested.ll
```

## N04 — an optimized C caller loses the calloc failure test

**Reproduced in the npkcee to LLVM path.** On 2026-12-30 the adjacent checkout was at `532e5cef` and the npkcee 0.1 executable had SHA-256 `836192c63c78dcc53263ef27e329e364ff4baf75c7b23cd02c89984abfca7ef3`. [calloc.c](calloc.c) requests 2^63 elements of two bytes each. With our library it should return status 0 because the product overflows. GCC 15.2 at both levels and npkcee at O0 give 0. npkcee at O2 gives 1. The optimized object has no reference to calloc. Repeat after `scripts/suite.sh` with the sister binaries on PATH and `LLVM_BIN` set as in the README.

```bash
mkdir -p build/probes
flags=(-std=c17 -ffreestanding -fno-builtin -fno-stack-protector -nostdinc -Iinclude)
for level in 0 2; do
    npkcee "${flags[@]}" -O"$level" -S -emit-llvm research/calloc.c -o "build/probes/calloc$level.ll"
    npkcee "${flags[@]}" -O"$level" -c research/calloc.c -o build/probes/calloc.o
    nm -u build/probes/calloc.o
    npkld -static --gc-sections -o build/probes/calloc build/suite/crt1.o build/probes/calloc.o build/suite/libc.a
    build/probes/calloc
    echo "O$level status $?"
done
"$LLVM_BIN/opt" -O2 -S build/probes/calloc0.ll | grep -E 'call .*@calloc|ret i32'
"$LLVM_BIN/opt" -O2 -disable-simplify-libcalls -S build/probes/calloc0.ll | grep -E 'call .*@calloc|ret i32'
```

The first opt command also yields an unconditional `ret i32 1` on LLVM 20.1.8. The second preserves the call. Marking the declaration `nobuiltin` also preserved it in this experiment. The function-level `"no-builtins"` string alone was insufficient. This isolates the optimization independently of linking. [heap.c](../tests/heap.c) calls through a volatile function pointer for this case. Remove that indirection once the direct optimized probe returns 0 and the heap test still observes ENOMEM.

## N05 — invalid posix_memalign alignment

With errno initially EDOM and alignment 24, glibc 2.43, musl 1.2.5 and npklibc all return EINVAL without changing the output pointer. On this host musl also changed errno to EINVAL. Our policy preserves errno. The shared test checks the result and pointer. The separate `heap-npklibc policy` case also checks errno on invalid alignment and allocation failure.

## N06 — allocator reuse and mixed lifetimes

**Local tuning evidence.** On the same VM as N01, the first implementation at `03db10e` kept the entire spare arena in the last free list. A 2,048-byte malloc, final-byte write and free took about 42 ns per iteration. Keeping one empty arena separate avoids searching empty lists and relinking that arena on the next allocation. When partial spans exist, search those first.

We tried an unrolled size lookup with four comparisons after the largest size class. It did well with one live allocation but lost ground in a trace with 96 live slots. To separate scheduling delays from CPU work, we timed only `mixed()` in [bytes.c](bytes.c), changing the clock ID from 1 to 3 for thread CPU time. We linked the same GCC O2 object to three versions of the archive. We pinned to CPU 0, rotated the order, warmed up twice and recorded [15 samples](2026-12-30-mixed.csv) of 500,000 replacements per version. The medians were 73.04 ns originally, 74.96 ns with unrolled lookup and 68.86 ns with the [final lookup](../src/heap.npk). We kept the loop and a fast path for spans of at least half an arena. The comparison covers this machine and trace only.

Repeat the kernel and memory observations after `scripts/test.sh` with

```sh
strace -c -e trace=mmap,munmap,brk build/O2/heap-npklibc burst
strace -c -e trace=mmap,munmap,brk build/O2/heap-npklibc
for lib in npklibc musl glibc; do
    /usr/bin/time -f "$lib peak RSS %M KiB" "build/O2/heap-$lib"
done
```

For 10,000 consecutive allocations cycling through 2,047, 2,048 and 2,049 bytes, the whole process made two mmap calls, one for the stack and one for the arena. The full 12,000-operation trace made 253 mmap and 251 munmap calls, consistent with retaining that stack and one empty arena. A single run of the latter peaked at 3,060 KiB for npklibc, 1,584 KiB for musl and 3,812 KiB for glibc. These totals include the executable.

[The final samples](2026-12-30-heap.csv) use the monotonic clock, one warm-up and seven rotated trials per library. Each fixed-size iteration allocates, touches the last byte and frees immediately. There are 100,000 iterations per sample except at 65,536 bytes, where there are 5,000. The mixed row uses 500,000 replacements with sizes from 1 to 4,096. Its zero in the CSV size field indicates a variable size. All figures below are medians in nanoseconds per operation.

| Request | npklibc | musl | glibc |
| --- | ---: | ---: | ---: |
| 8 | 18.50 | 277.72 | 6.22 |
| 64 | 18.67 | 276.39 | 6.39 |
| 2,047 | 18.37 | 219.25 | 22.93 |
| 2,048 | 18.30 | 211.04 | 23.24 |
| 2,049 | 18.45 | 210.57 | 23.17 |
| 4,096 | 18.46 | 266.43 | 22.74 |
| 96 live slots, mixed sizes | 58.77 | 534.25 | 76.60 |

On this VM npklibc was faster than both references in the mixed trace and near 2 KiB. Small requests still took nearly three times as long as glibc. These tests do not measure concurrent allocation, fragmentation over long runs or general program speed. In the same run the stock Nitpick string probe rose from 1,778 to 10,211 ns between 2,048 and 2,049 bytes. The separate C heap does not change that runtime behavior.

## N07 — open_memstream length after seeking back to the end

[The reduced program](memsize.c) writes six bytes, changes the second one and seeks to offset six. All three libraries report position six before close. With no more writes, glibc 2.43 and npklibc publish size six on close. The pinned musl 1.2.5 publishes two, the position following the edit. We follow the [POSIX open_memstream rule](https://man7.org/linux/man-pages/man3/open_memstream.3p.html) and report the smaller of the current position and the maximum written length. We keep that maximum across seeks. A subsequent write beyond the end fills the gap with zero bytes.

`scripts/test.sh` records each result and requires six from npklibc at both optimization levels. The number returned by each executable is the published size. To reproduce after the test run, use

```sh
for lib in glibc musl npklibc; do
    "build/O2/memsize-$lib"
    echo "$lib size $?"
done
```

[The shared test](../tests/memory.c) also writes one more byte after the seek. That case agrees across the three libraries. The fixed buffer tests exercise the separate [fmemopen rules](https://www.man7.org/linux/man-pages/man3/fmemopen.3p.html) for read, write and append modes.

## N08 — the cost of reading a line one byte at a time

[streams.c](streams.c) writes roughly 2 MiB of fixed-size newline-terminated records to a temporary file, flushes, reads the records with fread, rewinds and repeats with getline. It reuses the line allocation. Each phase checks the count and the read phases check the delimiter and final record. Writes include the final flush. Reads use the page cache. Record lengths include the newline.

[The raw samples](2026-12-31-streams.csv) use the VM and compiler versions in N01, CPU 0, a warm-up and seven rotated runs per library. Median monotonic time in nanoseconds per record follows. The first three columns use the final code. The last column shows the original npklibc line reader from `3901e92` linked with the same harness.

| Operation and bytes | npklibc | musl | glibc | Earlier npklibc getline |
| --- | ---: | ---: | ---: | ---: |
| fread 2,048 | 723 | 1,141 | 594 | |
| fread 16,384 | 2,418 | 2,750 | 2,430 | |
| fwrite 2,048 | 1,201 | 1,646 | 1,023 | |
| fwrite 16,384 | 5,190 | 5,430 | 6,400 | |
| getline 64 | 63 | 85 | 34 | 853 |
| getline 2,047 | 1,150 | 2,271 | 617 | 27,040 |
| getline 2,048 | 1,106 | 2,281 | 655 | 27,074 |
| getline 2,049 | 1,143 | 2,311 | 625 | 26,907 |
| getline 16,384 | 8,856 | 18,688 | 5,081 | 214,281 |

The first loop called fgetc for every byte. [The revised loop](../src/stream.npk) scans the readable part of a buffer in aligned eight-byte words and checks a possible match bytewise. It copies the resulting chunk through the checked Nitpick byte routine. Refills and pushback still use the ordinary single-character path. We kept the simple loop after a four-word variant gave mixed results. The [page boundary tests](../tests/guards.c) exercise all 256 delimiter values. At 2,048 bytes this took about 1/24 of the original time. It still took 1.69 times as long as glibc. The separate stock Nitpick concatenation test remains in place.

These results measure cached sequential transfers on one VM. They leave substantial work on small records and do not predict cold storage, terminal or multithreaded performance. Recheck with the same script on another machine before generalizing.

## N09 — local strings introduce a runtime dependency at O0

Run [literal.sh](literal.sh) against the pinned tools from N01. [literal.npk](literal.npk) contains two ways to read the same literal. The script links each separately with only reachable code, compiles with LLVM 20.1.8, then lists undefined symbols. Only `named -O0` references `npk_dalloc`. The compiler emits a drop routine for a local string binding. LLVM eliminates the dependency at O2. Merely linking that call at O0 would require more of the language runtime than the libc startup provides.

[The diagnostic code](../src/diagnostics.npk) and the formatters take a pointer directly from each literal and use an explicit length. This works at both levels. The [artifact gate](../tests/run.py) rejects unexpected allocator calls. Retest on a new compiler pin and revisit the spelling when a named literal no longer needs a deallocation routine. This is a link dependency observation. It does not establish a free of static memory at run time.

## N10 — variadic functions and split stacks

With the pinned LLVM 20.1.8, giving the variable-argument entry point a split-stack attribute fails in `llc` during prologue generation with “Segmented stacks do not support vararg functions.” This can be reproduced from a successful optimized build without modifying the library sources.

```sh
source scripts/common.sh
ulimit -c 0
llvm-dis build/O2/core.opt.bc -o - | sed '/^define i32 @snprintf(/s/ #/ "split-stack" #/' >build/O2/vararg-stack.ll
llc -O2 -filetype=obj build/O2/vararg-stack.ll -o /dev/null
```

Keep the ordinary C capture frame and the non-inlined, checked `v` call in [abi.py](../scripts/abi.py). On a new backend, rerun the reproducer and [mixed callback](../tests/variadic.c) before changing that boundary.

## N11 — lookahead after a width-limited field

The pipe in [scan.c](../tests/scan.c) contains just `87` with its writer still open. Local glibc 2.43 blocked on `fscanf(f, "%2u", &b)` with a blocking pipe, hitting the 30 second test timeout. With `O_NONBLOCK` all three libraries return one assignment and the value 87. On this machine glibc sets the stream error indicator, musl 1.2.5 and npklibc leave it clear. This observation is specific to the tested versions. For npklibc the test requires no error. The scanner defers refills until it needs another byte.

## N12 — integer and string format costs

[format.c](format.c) prints two fixed integers and a byte string, then scans the produced text. The prefix is 17 bytes. The table gives string lengths alone and median nanoseconds per call. [Raw samples](2026-12-31-format.csv) include the initial O2 implementation at `a1ba3f7` linked with the same harness and the full `scripts/bench.sh` run at `587c5fb`. The hardware and software are listed in N01. Each run includes a warm-up and seven rotated trials on CPU 0. The initial link was suitable only at O2 because of N09.

| Operation and string bytes | npklibc | musl | glibc | Initial npklibc |
| --- | ---: | ---: | ---: | ---: |
| snprintf 16 | 242 | 441 | 109 | 235 |
| snprintf 2,047 | 1,136 | 710 | 131 | 2,016 |
| snprintf 2,048 | 1,125 | 693 | 131 | 1,959 |
| snprintf 2,049 | 1,123 | 688 | 133 | 2,105 |
| snprintf 16,384 | 7,496 | 2,805 | 471 | 14,318 |
| sscanf 16 | 111 | 209 | 220 | 120 |
| sscanf 2,047 | 787 | 3,739 | 6,010 | 4,484 |
| sscanf 2,048 | 783 | 3,759 | 5,264 | 4,411 |
| sscanf 2,049 | 779 | 4,243 | 6,283 | 4,453 |
| sscanf 16,384 | 5,517 | 28,886 | 40,391 | 35,646 |

For `sscanf` an in-memory string field now scans directly to the first delimiter or width limit, copies one span and advances the cursor once. Keep the stream path for actual streams. For `snprintf`, use `strlen` when precision is absent and retain the bounded scan for explicit precisions. The [protected page test](../tests/render_limits.c) checks the distinction. Long output still misses the performance goal. Investigate the scalar string scan in N02 and small-field formatting overhead separately. Both paths avoid repeated Nitpick concatenation. The standalone runtime in the same run went from 1,795 ns at 2,048 bytes to 11,176 ns at 2,049. Neither C routine showed that step. Recheck after a compiler, runtime or string builder change.

## N13 — clock reads and Gregorian conversion

The [system benchmark](system.c) times 100,000 calls per batch on CPU 0. Each round rotates the three binaries. Discard the warm-up and keep seven batches. Each clock read must return a valid nanosecond field, and the UTC test advances one day per iteration starting on 1900-01-01 and checks the weekday. The matching test alternates a matching and non-matching suffix with `FNM_PATHNAME`. `getpid` gives a comparison with a simple syscall. Bytes and offset are zero for all four operations.

Local run on 2026-12-31 with a Xeon Gold 6146, Linux 7.0.0-56-generic, GCC 15.2, glibc 2.43, musl 1.2.5, the pinned npkc and LLVM 20.1.8. The table gives median nanoseconds per call. Compare the [first run](2026-12-31-system-before.csv) with the [second run](2026-12-31-system.csv). Both use the same benchmark. Reference columns are from the second run.

| Operation | npklibc before | npklibc after | musl | glibc |
| --- | ---: | ---: | ---: | ---: |
| `clock_gettime(CLOCK_MONOTONIC)` | 839.51 | 23.14 | 23.17 | 22.82 |
| `gmtime_r` | 89.38 | 24.98 | 21.15 | 36.11 |
| `fnmatch` | 94.00 | 80.05 | 108.52 | 39.50 |
| `getpid` | 739.57 | 654.59 | 662.90 | 644.67 |

The initial clock read always entered the kernel. The [vDSO path](../src/vdso.npk) resolves the kernel's mapped clock function on demand. Recheck the [forced fallback](../tests/clock_fallback.c) and rerun `scripts/bench.sh` on kernels with different clocksources. The first resolution is amortized in this test. Other clock APIs still use syscalls.

The original UTC conversion recomputed January boundaries and walked the months. [calendar.npk](../src/calendar.npk) now breaks days into 400-year cycles and uses the repeated five-month pattern starting in March. It retains the checked arithmetic and rejects years that cannot fit in `struct tm`. See the independent [146,097-day test](../tests/calendar.c).

Load varied between runs. Neither `fnmatch` nor `getpid` changed, and even the glibc matching time changed substantially. Treat the two targeted gains as local evidence. Next measure patterns with long literal runs, bracket sets and several retry points before specializing matching. Keep timing outside the CI pass criteria.

## N14 — changes to the floating-point environment under optimization

Two independent effects showed up on 2026-12-31. In [the caller probe](rounding.c), set the rounding mode down and compare `nearbyint(1.5)` to 1. With the sibling npkcee binary (SHA-256 `836192c63c78dcc53263ef27e329e364ff4baf75c7b23cd02c89984abfca7ef3`) the default optimized caller returned 1. The same caller built with `-frounding-math` returned 0. GCC and Clang returned 0 with both sets of flags. Reproduce after `scripts/build.sh` with the desired compiler on PATH.

```sh
source scripts/common.sh
for option in '' -frounding-math; do
    npkcee -O2 -std=c17 -fno-builtin -ffreestanding -fno-stack-protector \
        -nostdinc -Iinclude $option -c research/rounding.c -o build/rounding.o
    ld.lld -static --gc-sections -o build/rounding \
        build/O2/crt1.o build/rounding.o build/O2/libc.a
    build/rounding && echo pass || echo "status $?"
done
```

The original [environment caller](../tests/environment.c) exited 43. Its optimized object retained the call but assumed the nearest-mode result in the comparison. Use the dynamic rounding flag for callers that depend on mode changes. Recheck the probe on compiler updates.

Separately, the original LLVM adapter allowed an ordinary addition to quiet a NaN. At `-O2` that addition could execute even for equal finite operands, with a select choosing the correct return value. `nextafterl(LDBL_MAX, LDBL_MAX)` then raised a spurious overflow. The [adapter](../scripts/math_abi.py) now uses strict constrained arithmetic for these conditional operations. [The regression test](../tests/elementary.c) checks flags as well as results for adjacent values, integral rounding and positive differences at both optimization levels.

## N15 — rounding into the smallest normal value

With nearest-even rounding, `strtof("0xffffffp-150", 0)` produces `FLT_MIN`. Our first implementation checked the final exponent alone and missed `ERANGE`. At this midpoint the value is still tiny when rounded to 24 bits with no lower exponent bound. A slightly larger input can still round to the same normal float while losing tininess in that first test. [binary.npk](../src/binary.npk) now distinguishes those cases. The [MPFR corpus](../tests/mpfr_oracle.py) probes the boundary on both sides, with both signs in each format and rounding direction.

On 2026-12-31, npklibc and glibc 2.43 matched all 3,156 oracle values and range indicators. The musl 1.2.5 build had 130 differing values and 299 differing range indicators. These counts can overlap. For example, under downward rounding, converting positive `0x1.0p-151` to float returned negative zero with musl and positive zero with the other two libraries and MPFR. All three set `ERANGE`. The first four bytes below encode the float in little-endian order and the last byte records the range indicator.

```sh
for lib in npklibc glibc musl; do
    printf '3f0x1.0p-151!\n' | build/O2/real_input-$lib-gcc | od -An -tx1
done
```

For a longer local sweep, run `python3 tests/mpfr_oracle.py build/O2/real_input-npklibc-gcc` after `scripts/test.sh`. All 22,272 extra conversions matched for GCC and Clang callers at both optimization levels and for the optimized npkcee caller. Keep the ordinary corpus in CI and recheck the reference differences when changing versions.

## N16 — elementary math and real number conversion

On 2026-12-31, [the floating benchmark](floating.c) ran 50,000 calls per batch. Each batch uses a single input and checks the results. The square root and floor arguments come from volatile loads. Compare the [initial timings](2026-12-31-floating-before.csv) with the [full benchmark run](2026-12-31-floating.csv) after optimizing conversion and integral rounding. Both use CPU 0, the same host and tool versions as N13, one warm-up and seven interleaved trials. The table gives median ns per call. Reference columns come from the second run.

| Operation and input | npklibc before | npklibc after | musl | glibc |
| --- | ---: | ---: | ---: | ---: |
| `sqrt(2.25)` | 1.95 | 1.65 | 1.61 | 1.82 |
| `floor(-3.125)` | 100.34 | 4.13 | 2.85 | 1.86 |
| `strtod` on `1234.56` | 630.42 | 95.14 | 136.60 | 87.07 |
| `strtod` on `3.1415926535897931e-201` | 2660.41 | 879.88 | 1875.94 | 252.04 |
| `snprintf` on π as `%.17g` | 220.07 | 189.44 | 327.27 | 181.10 |
| `sscanf` on `1234.56` as `%lf` | 639.84 | 96.14 | 234.62 | 159.61 |

The short decimal now needs only one rounded hardware division after parsing. The longer input still requires [multiword arithmetic](../src/limbs.npk), which now extracts up to 31 quotient bits per step. The common float and double integral operations use [a direct bit path](../src/math.npk) without unpacking the full extended representation. Each change keeps the Nitpick checks enabled.

For these inputs, short decimal parsing, printing and square root came within 10% of the faster reference. Scanning was faster than both references. Floor and the larger exponent still cost about 2.2 and 3.5 times the glibc medians. Next vary exponents, digit counts, signs and rounding directions in the same batch before deciding where to specialize. Keep N15 as a check on any faster conversion. Timings for unchanged operations also moved between runs, so small differences need more samples.

The separate N01 concatenation workload still took 1,557 ns at 2,048 bytes and 9,504 ns at 2,049 bytes. The floating formatter writes directly to the destination and [the tests](../tests/real_io.c) cross that boundary with three consecutive precisions. Repeat the standalone measurement when the string builder is available.

## N17 — real math regression cases

The [regular and larger reports](real-math.md) give per-function results for all three precisions. These local failures on 2026-12-31 influenced the [C checks](../tests/trans.c) and [MPFR corpus](../tests/trans_oracle.py).

- **Small ratio in the left half-plane.** In the first larger run `atan2(0x1665c68bc7ddf7p-848, -0x1caa44ee6e02b7p-810)` differed by 6,401 binary64 steps. The smaller case `atan2(0x1p-36, -1)` differed by 32,768. Approximating arctangent by its argument is accurate here. Dropping that argument when subtracting from π loses significant bits. [angles.npk](../src/angles.npk) retains the linear term before rounding. The corpus checks both axes and both signs near the switch.
- **Exponential table selection.** For `pow(0x1adf625cdb22a8p-52, 0x1a0f8594060ebcp-50)`, the first binary64 shortcut was off by 51 steps. It chose a table entry from the high part of the product alone, then evaluated a polynomial on a residual outside the intended interval. [quick.npk](../src/quick.npk) includes both parts when selecting the entry and retains their separate low bits in the subtraction.
- **An underflow flag on a normal result.** `atan(0x1p-410)` rounded to its argument and raised underflow while evaluating a cubic correction. The binary64 shortcut now limits the exponent before doing arithmetic. Test the result and flags after clearing the environment, including at O2.
- **Exact powers.** Upward rounding of `log10(10)` initially gave the next number above one. Downward rounding of `pow(10,2)` gave the number below 100. [exponential.npk](../src/exponential.npk) detects exactly representable integer powers of ten and uses exponentiation by squaring for small integral exponents. These cases now have exact assertions in addition to the distance checks.

All four were library defects. The pinned compiler lowered the 128-bit and 256-bit arithmetic and the 512-bit window extraction without external arithmetic helpers at both optimization levels. [The archive check](../tests/run.py) enforces that boundary. Keep the wide integer implementation available for the extended format while Nitpick's native float arithmetic tops out at binary64.

## N18 — common binary64 paths and large angles

[trans.c](trans.c) cycles through 256 values starting at 0.25 in steps of 1/512, ending just below 0.75. Each batch accumulates 32,768 results and checks that the sum is finite and nonzero. The second argument is 1.75 for `pow` and 0.5 for `hypot` and `atan2`. The large sine workload multiplies each input by 2^900. All use the ordinary nearest mode. Run `scripts/bench.sh` to collect the current results.

Local run on 2026-12-31, CPU 0, Xeon Gold 6146, Linux 7.0.0-56-generic, GCC 15.2, glibc 2.43, musl 1.2.5, the pinned Nitpick compiler and LLVM 20.1.8. Median wall time in ns per call over seven interleaved trials after one warm-up. Compare [the original wide routines](2026-12-31-trans-before.csv) with [the final run](2026-12-31-trans.csv). The first run timed the math executable in isolation and the final one included the other benchmark programs between trials. Reference columns are from the final run.

| Operation | npklibc before | npklibc after | musl | glibc |
| --- | ---: | ---: | ---: | ---: |
| `sin` | 190.94 | 6.16 | 4.82 | 7.73 |
| `cos` | 186.37 | 6.90 | 5.67 | 7.22 |
| `tan` | 347.92 | 10.46 | 10.29 | 9.06 |
| `exp` | 240.78 | 13.11 | 5.75 | 5.99 |
| `log` | 343.35 | 15.18 | 6.60 | 5.54 |
| `pow` | 503.49 | 39.71 | 24.11 | 18.60 |
| `cbrt` | 831.85 | 16.62 | 9.30 | 20.04 |
| `hypot` | 252.52 | 5.04 | 8.81 | 7.09 |
| `atan2` | 343.76 | 22.71 | 18.02 | 17.63 |
| `asin` | 487.95 | 15.85 | 9.62 | 7.30 |
| `sin-large` | 199.91 | 237.51 | 123.72 | 64.47 |

The short [binary64 routines](../src/quick.npk) reduced median time for all ten ordinary inputs. On these particular inputs, `hypot` beat both references. Sine, cosine and cube root beat glibc but trailed musl. Only `hypot` met the target of at most 110% of the faster reference time. These ranges favor the shortcuts. Time wider angles, varied exponents, argument distributions that cross the guards and non-default rounding modes separately before drawing conclusions about applications.

The large sine case kept the wide path. Its apparent 19% slowdown coincided with changes in reference timing and machine load. To check it, link the same [benchmark](trans.c) with each archive, once with the math object from `91b1d36` and once with the version from `de532ad`. In a private copy of [timer.h](timer.h) select clock 3 for thread CPU time instead of clock 1. Alternate which executable runs first on CPU 0, discard the first pair and keep eleven pairs. The [paired samples](2026-12-31-trans-paired.csv) gave 202.82 ns before and 200.24 ns after. The earlier slowdown did not repeat. The final wall-clock comparison with glibc still leaves a large gap for full-range reduction.

The separately linked math benchmark's text and read-only data grew from 30,837 to 57,593 bytes by GNU `size`. Much of that space goes to the tables. Next isolate the table cost for one-function programs, and try sharing the reduction with smaller kernels at large magnitudes. Recheck both [MPFR corpora](real-math.md) and the floating environment before accepting an optimization.

## N19 — complex calls and small real arguments

The [accuracy report](advanced-math.md) includes a two-step error in the binary64 log gamma approximation near one. Moving the last interval back to the scaled calculation fixed that input. Computing a half power through the complex logarithm also produced a nonzero real component on the negative axis. The principal square root now handles exponents ±0.5 directly. Both cases have fixed tests. A trial fault in `remquo` changed a quotient of five to one. The initial random sample missed it. The [driver](../tests/advanced.py) now includes every low three-bit pattern with both signs, halfway cases and the transition across 128.

Run `scripts/bench.sh` for the [20-operation workload](advanced.c). The inputs cover 256 doubles from 0.25 through 0.748046875 in steps of 1/512. The test adds one for `acosh`. Complex inputs have imaginary part 0.5. The benchmark consumes both components of each complex result. Each timed batch uses 8,192 calls at default rounding. GCC 15.2.0 compiled the static callers at O2 with builtins disabled. These are medians in ns/call from seven interleaved samples after warm-up on CPU 0 of a Xeon Gold 6146, Linux 7.0.0-56-generic. The build used LLVM 20.1.8 and the pinned Nitpick compiler.

The [initial run](2026-12-31-advanced-before.csv) used the scaled kernels in `f4ad768` and timed just this workload with the same interleaving. The [final run](2026-12-31-advanced.csv) used the full benchmark driver. The reference columns come from the final run.

| Operation | Initial npklibc | Final npklibc | musl 1.2.5 | glibc 2.43 |
| --- | ---: | ---: | ---: | ---: |
| `sinh` | 295.10 | 12.56 | 14.99 | 13.33 |
| `cosh` | 296.65 | 12.76 | 12.90 | 7.68 |
| `tanh` | 378.53 | 12.11 | 15.92 | 12.59 |
| `asinh` | 695.63 | 11.96 | 19.75 | 20.40 |
| `acosh` | 574.93 | 15.91 | 15.96 | 19.33 |
| `atanh` | 466.52 | 17.15 | 15.08 | 15.21 |
| `erf` | 951.16 | 12.03 | 4.68 | 33.20 |
| `erfc` | 1161.99 | 12.18 | 5.31 | 32.73 |
| `tgamma` | 1414.11 | 17.22 | 47.72 | 81.52 |
| `lgamma` | 1375.42 | 17.84 | 15.77 | 48.79 |
| `fma` | 49.97 | 53.25 | 14.24 | 2.40 |
| `remquo` | 34.41 | 35.23 | 7.20 | 8.07 |
| `cabs` | 289.04 | 5.26 | 7.72 | 6.25 |
| `carg` | 358.57 | 19.23 | 15.86 | 15.07 |
| `csqrt` | 567.21 | 558.73 | 21.83 | 18.14 |
| `cexp` | 491.36 | 44.50 | 15.24 | 16.97 |
| `clog` | 712.00 | 711.02 | 32.60 | 100.30 |
| `cpow` | 1365.16 | 1215.86 | 59.24 | 121.42 |
| `csin` | 659.93 | 49.79 | 49.63 | 39.38 |
| `casinh` | 1909.77 | 1603.38 | 68.13 | 63.48 |

Six of the 20 medians met the target of at most 110% of the faster reference time. These were `sinh`, `tanh`, `asinh`, `acosh`, `tgamma` and `cabs`. Small differences such as the 0.05 ns lead on `acosh` are within ordinary run variation. The [table-based kernels](../src/ordinary.npk) favor this input range. The advantage cannot be extrapolated to large arguments, directed rounding, the other precisions or mixtures of short and extended calculations.

The apparent 6.6% slowdown in `fma` prompted a [paired run](2026-12-31-advanced-paired.csv). Link the same benchmark twice using the initial and final `advanced.o`, changing the clock ID in a private copy of [timer.h](timer.h) to 3 for thread CPU time. Alternate which executable goes first on CPU 0 and drop one warm-up pair. Eleven pairs gave 52.45 and 52.78 ns respectively. The larger slowdown did not repeat. This software path keeps the full product on baseline x86-64 and still trails both references.

GNU `size` reported 71,701 bytes of text and read-only data for the initial benchmark and 162,589 for the final one. The latter now also pulls in real math for `cabs` and `carg`. Measure single-function links before adding more tables. The largest remaining timing gaps include complex roots, logarithms, powers and inverse functions. Next test scaled hardware square roots with a residual correction for the small component. Preserve subnormal inputs and check the two sides of each cut before shortening the general path.

## N20 — locale objects and collation

The [locale caller](../tests/locales.c) on glibc 2.43, musl 1.2.5 and npklibc produced identical formatted dates and ordering signs. The implementations differ on policy. A local probe of `setlocale(LC_ALL,"C.UTF-8")` gave a maximum character width of six on glibc and four on musl. In C, their codeset names were `ANSI_X3.4-1968` and `ASCII` respectively. glibc rejected an unavailable locale name while the musl build accepted it. The [npklibc choices](../docs/abi.md#locales) are a four-byte UTF-8 maximum, the first C codeset spelling and rejection of unavailable names. Programs can round-trip a saved mixed name within each library. Moving that spelling between libraries is unreliable.

### Checked scans and code placement

The first version of `strxfrm` checked destination capacity at each byte of a transformation. The API requires the full input length even when the destination is too small. The [current implementation](../src/strings.npk) computes the length first so the copy can use checked slices with a known extent. At O2, LLVM 20.1.8 unrolled the length loop in groups of 16. A group still tests each byte before loading its successor. Inspect the result with `objdump -dr build/O2/strings.o`. The [protected-page tests](../tests/guards.c) enforce the stopping point.

An early [paired experiment](2026-12-31-locales-paired.csv) also unrolled comparison in pairs. We linked the same [locale caller](locales.c) against two copies of the archive with only the string object changed, from `7c80142` to `8755e87`. We used thread CPU time, alternated order on CPU 0, discarded one warm-up pair and retained eleven pairs. At 2,048 bytes the median comparison fell from 1,085 to 814 ns. The full benchmark on that revision measured 1,351 ns of wall time for the same comparison. The two executables had different code addresses.

The [placement experiment](locale_layout.py) adds 16, 32, 48 or 64 unexecuted bytes before the caller while keeping the compiler, inputs and clock fixed. The script checks the linked function addresses with `nm`. Each column below gives the function's entry address modulo 64. The [raw samples](2026-12-31-locales-layout.csv) cover six lengths and seven interleaved rounds after a discarded warm-up. The label `O2` identifies the final implementation. These are medians in ns per 2,048-byte call.

| Operation and string object | 0 | 16 | 32 | 48 |
| --- | ---: | ---: | ---: | ---: |
| Comparison, original | 1,078 | 1,065 | 1,073 | 803 |
| Comparison, grouped | 1,320 | 812 | 1,306 | 1,336 |
| Comparison, final | 1,074 | 1,077 | 1,065 | 811 |
| Transformation, original | 1,605 | 1,078 | 1,600 | 1,066 |
| Transformation, grouped | 616 | 724 | 607 | 720 |
| Transformation, final | 647 | 675 | 652 | 687 |

The comparison gain reversed at three placements, so the final code keeps the shared `strncmp` loop. The new transformation reduced time by 35–60% at 2,048 bytes and improved every measured placement from 256 through 8,192 bytes. At 16 bytes the result was mixed. GNU `size` measured 1,881 bytes of text in the original string object and 2,464 bytes in the final one. The experiment varies the whole executable layout. It does not identify which instruction or hardware effect accounts for the sensitivity.

To retest after a compiler change, save the old O2 `strings.o` under a distinct directory name before rebuilding. Use compatible object and startup ABIs. From the project root with the pinned LLVM tools on PATH, run the following for an object saved under `build/previous`. Without arguments the script measures just the current object. Output goes to `build/bench/layout/samples.csv`.

```sh
source scripts/common.sh
scripts/build.sh -O2
python3 research/locale_layout.py build/previous/strings.o
```

### Comparison with the native libraries

Run `scripts/bench.sh` to reproduce the [wall-clock experiment](2026-12-31-locales.csv). The table gives median ns per operation for seven interleaved samples after warm-up. The guest used CPU 0 of an Intel Xeon Gold 6146, Linux 7.0.0-56-generic, GCC 15.2.0 at O2, the pinned Nitpick compiler and LLVM 20.1.8. The query reads the current process `LC_CTYPE`. Selection alternates C and C.UTF-8, ending in C for the width query. Language information alternates a day and a month. The explicit date, duplication and string operations use the UTF-8 object. The two comparison inputs differ at the final byte. Each transformation has room for the full key and terminator.

| Operation | Bytes | npklibc | musl | glibc |
| --- | ---: | ---: | ---: | ---: |
| `setlocale-query` | — | 2.97 | 5.19 | 3.61 |
| `localeconv` | — | 1.08 | 1.04 | 9.19 |
| `nl_langinfo_l` | — | 3.36 | 34.25 | 3.10 |
| `uselocale` | — | 3.72 | 1.55 | 9.36 |
| `MB_CUR_MAX` | — | 1.98 | 1.09 | 1.04 |
| `strftime_l` | — | 179.07 | 1120.61 | 106.56 |
| `duplocale+free` | — | 4.64 | 270.29 | 126.86 |
| `strcoll_l` | 16 | 9.09 | 6.82 | 3.54 |
| `strcoll_l` | 256 | 141.25 | 96.90 | 8.45 |
| `strcoll_l` | 2047 | 1073.15 | 677.95 | 30.91 |
| `strcoll_l` | 2048 | 1070.67 | 677.59 | 28.80 |
| `strcoll_l` | 2049 | 1075.58 | 678.82 | 30.07 |
| `strcoll_l` | 8192 | 4200.29 | 2714.51 | 92.86 |
| `strxfrm_l` | 16 | 9.97 | 10.35 | 8.09 |
| `strxfrm_l` | 256 | 84.37 | 45.71 | 17.88 |
| `strxfrm_l` | 2047 | 652.52 | 349.78 | 40.73 |
| `strxfrm_l` | 2048 | 656.47 | 342.59 | 43.72 |
| `strxfrm_l` | 2049 | 648.58 | 338.34 | 40.06 |
| `strxfrm_l` | 8192 | 2531.80 | 1315.52 | 118.93 |

The query, conventions, language lookup and duplicate/free pair were within 10% of the faster reference or ahead on this run. Duplication reuses one of 64 immutable slots, so its cost says little about future support for external data. Selection and date formatting fell between the references.

Neither string operation shows a step from 2,048 to 2,049 bytes. In the same run the standalone [Nitpick concatenation control](concat.npk) rose from 1,554 to 9,570 ns, consistent with N01. These C interfaces work directly on caller buffers and do not construct Nitpick strings.

The absolute cost remains high. At 2,048 bytes comparison took 1.58 times as long as musl and 37 times as long as glibc. Transformation took 1.92 and 15 times as long, respectively. On the next compiler pin, check the generated per-byte branches, repeat the placement test and keep the page-boundary checks in place. Test early differences and short destinations separately before generalizing from these long scans.

## N21 — UTF-8 conversion, wide character data and build time

### Where the references differ

The [test callers](../tests/wide_checks.py) round-tripped every Unicode scalar and produced matching transcripts on glibc 2.43, musl 1.2.5 and npklibc. Some behaviors outside that shared corpus need an explicit choice.

- In C, glibc rejected byte 0xFF and musl mapped it to U+DFFF. npklibc follows strict ASCII. In C.UTF-8, glibc accepted the byte sequence F5 80 80 80 as 0x140000. The new decoder and musl reject it. The [prefix tests](../tests/multibyte.c) also reject impossible second bytes immediately.
- With the first two bytes of a three-byte euro sign, glibc's `mbsnrtowcs` consumed both bytes and saved a prefix. musl left the cursor in place and the state initial. npklibc consumes the prefix and can finish it from a new buffer. The [streaming example](../examples/utf8.c) demonstrates this pattern using the single-scalar API.
- The [full property scan](../tests/properties.c) compared a mask of twelve classes, cell width and both simple case deltas. All 1,114,112 records in the local glibc build matched the [Unicode 17 ranges](../data/unicode-17.txt). musl differed on at least one field in 977,584 records. Of these, 816,744 use the default unassigned or surrogate record in npklibc. Private-use characters and different punctuation conventions also contribute. The counts describe these builds and include code points outside ordinary text. See the [data source and reproduction steps](../docs/testing.md#regenerate-the-unicode-tables).

### Language and compiler observations

The pinned compiler accepted equality on a generic element but rejected `s[i] > s[j]` for unconstrained `T` with `NITPICK-TYPE-008`. [Two-Way search](../src/text.npk) keeps the ordered part concrete and shares its matching loop across bytes and signed wide elements. A separate `NITPICK-BORROW-015` caught returning a pointer into a buffer while a mutable slice still held the root. [The bounded wide copy](../src/wstrings.npk) now scopes the checked views to its copy and fill calls.

The [table generator](../scripts/wide_abi.py) packs the range data into 8,704 page numbers and 267 distinct pages of 128 row numbers, all 16-bit. The 204 records each contain four 32-bit fields. The resulting index and records occupy 89,024 bytes. Builds verify the range file and need no host locale database.

The combined core unit became expensive to optimize. [Separating the units](../src/language.npk) kept the locale state and calendar templates together and the heap private. To reproduce the [three rounds](2026-12-31-utf8-build.csv), retain the O2 bitcode before optimization from `bc93f74` and `ad839bc`. Time `opt -O2 -disable-simplify-libcalls -verify-each` on the former core and the latter core and language units separately, writing to `/dev/null`. Alternate order on one CPU. Median total user plus system CPU time fell from 31.03 to 17.78 seconds, about 43%. These figures cover the optimizer step alone. The total text reported by GNU `size` rose from 225,351 to 226,141 bytes for the two objects together.

### Conversion experiments

The [benchmark](unicode.c) alternates one-, two-, three- and four-byte scalars. The string tests use ASCII or repeated `Aé中🌍` sequences with an ASCII tail to fill exactly the indicated number of UTF-8 bytes. They check both converted buffers, terminators and final source pointers. `wcslen` uses the ASCII wide array with that many wide elements.

The [decoder](../src/multibyte.npk) checks each continuation as it becomes available. The two string loops handle up to eight consecutive ASCII elements at a time when both counts permit, stopping before NUL or a non-ASCII unit. No speculative load across a terminator is needed. Moving the pending-state check outside the encoding loop also removed a slowdown measured on 16-byte mixed strings.

For the [placement experiment](2026-12-31-utf8-layout.csv), save `build/O2/language.o` from `ad839bc` as `build/base/language.o`. Build the final version, source `scripts/common.sh` and run `python3 research/locale_layout.py --unicode build/base/language.o`. The script rotates the order of eight executables and uses thread CPU time, with seven retained rounds after warm-up on CPU 0. Compare medians at matching entry addresses modulo 64 for the two Nitpick string conversion kernels. The table shows the range of reductions at 2,048 bytes across all four placements.

| Direction | ASCII | Mixed text |
| --- | ---: | ---: |
| UTF-8 to wide | 71.9–79.9% | 23.4–33.0% |
| Wide to UTF-8 | 70.9–82.4% | 22.6–25.3% |

Both directions improved in every placement at every tested size from 256 through 8,192 bytes. At 16 bytes the mixed decoder ranged from 0.3% slower to 14.7% faster. Treat small changes with caution.

### Native comparison

Run `scripts/bench.sh` to repeat the [wall-clock measurements](2026-12-31-utf8.csv). These are median ns per call for seven interleaved rounds after warm-up, using GCC 15.2.0 at O2 with builtins disabled, LLVM 20.1.8, Nitpick `2ab8d2c4`, CPU 0 on a Xeon Gold 6146 guest and Linux 7.0.0-56-generic. The CSV includes all six string sizes.

The `mbs` rows measure `mbsrtowcs` and the `wcs` rows measure `wcsrtombs`. Each string sample covers approximately 1 MiB of UTF-8 input or output. The single-character tests make 262,144 calls per sample.

| Operation | Bytes or wide elements for `wcslen` | npklibc | musl | glibc |
| --- | ---: | ---: | ---: | ---: |
| `mbrtowc` | — | 8.50 | 5.51 | 18.02 |
| `wcrtomb` | — | 4.65 | 3.02 | 17.94 |
| `iswalpha` | — | 3.00 | 2.18 | 3.18 |
| `towlower` | — | 2.41 | 5.45 | 3.42 |
| `wcwidth` | — | 2.05 | 2.23 | 3.65 |
| `mbs-ascii` | 16 | 19.57 | 11.12 | 26.23 |
| `mbs-ascii` | 2048 | 1351.22 | 938.34 | 1382.33 |
| `mbs-ascii` | 8192 | 5502.38 | 3905.38 | 5632.54 |
| `wcs-ascii` | 16 | 22.24 | 16.31 | 44.31 |
| `wcs-ascii` | 2048 | 1881.89 | 1621.61 | 4196.96 |
| `wcs-ascii` | 8192 | 7505.19 | 6455.79 | 16870.45 |
| `mbs-mixed` | 16 | 59.13 | 20.75 | 42.20 |
| `mbs-mixed` | 2048 | 5899.57 | 2274.83 | 2618.87 |
| `mbs-mixed` | 8192 | 23463.66 | 9215.31 | 9897.37 |
| `wcs-mixed` | 16 | 42.63 | 22.86 | 41.25 |
| `wcs-mixed` | 2048 | 3336.03 | 2899.67 | 3033.61 |
| `wcs-mixed` | 8192 | 13283.66 | 11583.91 | 12086.83 |
| `wcslen` | 16 | 7.03 | 5.24 | 2.33 |
| `wcslen` | 2048 | 777.72 | 534.95 | 43.77 |
| `wcslen` | 8192 | 3063.91 | 2154.27 | 217.85 |

At 2,048 bytes, ASCII decoding was close to glibc and encoding took less than half its time. musl was faster in both directions. Mixed encoding took about 10% longer than glibc and 15% longer than musl. Mixed decoding still took 2.25 times as long as glibc and 2.59 times as long as musl. The O2 object contains a call to the restartable decoder on the non-ASCII path. Measure the cost of that call separately before changing the shared logic. Long `wcslen` scans also need work, with the same page-boundary constraint as the [byte scans](#n02--first-byte-loop-costs).

The four npklibc conversion medians each varied by less than 2% across 2,047, 2,048 and 2,049 bytes. The [standalone concatenation control](#n01--the-string-construction-boundary) measured 1,565, 1,585 and 11,473 ns respectively in the same run. The runtime allocation step remains visible there. These conversion loops write into caller-provided buffers.

## N22 — wide streams and formatted I/O

### Where the references disagree

The common tests use the same UTF-8 input in all three libraries. The following local probes gave different results with glibc 2.43 and musl 1.2.5. The [stream](../tests/wide_io.c) and [format](../tests/wide_format.c) checks pin the choices for npklibc separately.

| Probe in C.UTF-8 | npklibc | glibc | musl |
| --- | --- | --- | --- |
| `fgetwc` at EOF after bytes E2 82 | `WEOF`, error only | `WEOF`, error only | `WEOF`, error and EOF |
| `sscanf("A中!", "%2ls%n", w, &n)` | 1 assignment, n = 4 | 1 assignment, n = 4 | EOF, n unchanged |
| `sscanf("\xff", "%lc", w)` | EOF | 0 | EOF |

Both encoding errors set `EILSEQ` in all three libraries. In the middle row, two wide elements consume four bytes. The field width counts complete characters and `%n` reports bytes. For comparison, `swscanf(L"é中!", L"%2s%n", bytes, &n)` sets n to 2 while writing five bytes and a NUL in all three. See the conversion rules for [fscanf](https://man7.org/linux/man-pages/man3/fscanf.3p.html), [fwscanf](https://man7.org/linux/man-pages/man3/fwscanf.3p.html) and [fwprintf](https://man7.org/linux/man-pages/man3/fwprintf.3p.html).

One integration bug needed two consecutive failed matches. A byte stream scanning `ab🌍` with `%l[a-z]` must put back the four bytes of the globe. A following `%d` rejects the lead byte too. The original single-byte pushback test refused that byte while the other three were still queued. The new test reads all four back from a nonblocking pipe and verifies their order.

### Repeating the measurements

Run `scripts/bench.sh` for current results. [wide_io.py](wide_io.py) discards one warm-up and retains seven trials in `build/bench/wide/samples.csv`. It rotates the library order and uses thread CPU time to reduce scheduling noise. The [saved trials](2026-12-31-wide-io.csv) used the same guest and toolchain as N01. Each optional baseline uses the current entry point and the same compiled C caller object. To include them, save an O2 archive from each indicated revision before running the script with the current build.

```sh
source scripts/common.sh
python3 research/wide_io.py --base build/7832776/libc.a --previous build/a5a1614/libc.a
```

[Wide workloads](wide_io.c) repeat `Aé中🌍` and end each line with LF. Sizes count wide elements, including LF and excluding the terminator. The 511, 512 and 513 element rows span 2,048 bytes of wide storage. The separately encoded UTF-8 has a different size. The file write timing includes a final flush. The memory stream also includes growth. The scan stops before LF. The suffixes `-s` and `-ls` identify format directives. The last two workloads use [a fixed integer prefix and a byte string](format.c). They measure changes to the previous package's byte interfaces.

Medians are in nanoseconds per call. The baseline is the first working wide implementation (`7832776`) for wide workloads and the previous package (`a5a1614`) for the last two. Change is the relative difference in npklibc time.

| Operation | Elements | Baseline | npklibc | musl | glibc | Change |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `fputws` | 16 | 137.72 | 86.70 | 133.29 | 99.54 | -37.0% |
| `fputws` | 2,048 | 15,608.95 | 10,053.95 | 11,355.70 | 10,891.23 | -35.6% |
| `fputws` | 8,192 | 62,978.31 | 40,221.81 | 45,729.19 | 43,652.88 | -36.1% |
| `fgetws` | 16 | 250.81 | 154.79 | 164.39 | 67.01 | -38.3% |
| `fgetws` | 2,048 | 31,562.31 | 18,805.34 | 21,239.61 | 7,584.70 | -40.4% |
| `fgetws` | 8,192 | 127,779.38 | 76,213.75 | 85,907.38 | 30,458.75 | -40.4% |
| `fputws-mem` | 16 | 337.96 | 134.35 | 253.71 | 85.16 | -60.2% |
| `fputws-mem` | 2,048 | 41,015.27 | 8,747.41 | 23,522.75 | 4,629.69 | -78.7% |
| `fputws-mem` | 8,192 | 162,988.75 | 35,867.19 | 99,697.50 | 19,412.38 | -78.0% |
| `swprintf-ls` | 16 | 76.58 | 50.20 | 277.05 | 30.92 | -34.4% |
| `swprintf-ls` | 2,048 | 4,826.64 | 1,266.69 | 27,792.92 | 177.52 | -73.8% |
| `swprintf-ls` | 8,192 | 19,163.44 | 5,183.88 | 112,414.94 | 1,082.69 | -72.9% |
| `swscanf-ls` | 16 | 145.87 | 70.45 | 448.99 | 118.59 | -51.7% |
| `swscanf-ls` | 2,048 | 13,523.92 | 4,679.27 | 51,286.20 | 7,316.66 | -65.4% |
| `swscanf-ls` | 8,192 | 53,824.75 | 18,832.69 | 208,606.50 | 29,665.00 | -65.0% |
| `snprintf-ls` | 16 | 257.66 | 125.80 | 568.52 | 104.88 | -51.2% |
| `snprintf-ls` | 2,048 | 27,848.02 | 12,530.98 | 62,857.36 | 8,250.42 | -55.0% |
| `snprintf-ls` | 8,192 | 111,791.44 | 50,221.69 | 252,281.38 | 33,307.25 | -55.1% |
| `swprintf-s` | 16 | 231.97 | 125.54 | 410.37 | 93.14 | -45.9% |
| `swprintf-s` | 2,048 | 24,005.83 | 12,692.23 | 46,228.58 | 11,436.83 | -47.1% |
| `swprintf-s` | 8,192 | 95,240.88 | 50,565.50 | 184,475.62 | 45,423.38 | -46.9% |
| `snprintf` | 0 | 202.62 | 207.75 | 379.15 | 95.80 | +2.5% |
| `snprintf` | 16 | 212.59 | 215.49 | 382.16 | 98.86 | +1.4% |
| `snprintf` | 2,048 | 922.13 | 861.36 | 683.17 | 125.51 | -6.6% |
| `sscanf` | 0 | 78.45 | 98.37 | 185.66 | 163.62 | +25.4% |
| `sscanf` | 16 | 100.34 | 113.96 | 200.31 | 206.76 | +13.6% |
| `sscanf` | 2,048 | 1,829.32 | 1,102.26 | 3,659.62 | 5,197.46 | -39.7% |

At 2,048 elements the file write and `swscanf` string case took less time than both references. File reads took about 2.5 times as long as glibc's. The wide-to-wide `swprintf` case still took 7.1 times as long as glibc's. Measure the length scan and the copy separately before changing the shared wide string helpers.

The first version sent each scalar through the generic stream path. [The current writer](../src/wio.npk) encodes straight into available space in a fully buffered stream and copies spans into wide memory streams. The reader tries a single decode for a contiguous scalar. If that fails it replays the bytes to stop at the exact invalid byte. Formatting avoids a second conversion pass when the field needs no leading padding. The wide timings at 2,048 elements fell by 36–79% against the first implementation.

The [standalone runtime control](#n01--the-string-construction-boundary) took 1,554, 1,554 and 9,485 ns of wall time at 2,047, 2,048 and 2,049 bytes. The separate CPU measurements showed less than 1% spread for each byte formatter there. At 511–513 and 2,047–2,049 wide elements the largest spread was 11.2% or less for growing memory streams and under 4.3% for the other six wide cases. These loops do not build Nitpick strings.

### Alignment and short scans

A single link hid how sensitive the byte benchmark is to code placement. The [placement run](2026-12-31-format-layout.csv) links one caller with each of three complete archives at four placements. Run `python3 research/locale_layout.py --format build/before/libc.a build/f1f293d/libc.a` after sourcing `scripts/common.sh`. Use `a5a1614` for `before` and `f1f293d` for the specialized parser before the last loop change. The current build is labeled `O2`. The linker inserts unused padding to shift the parser entry in 16-byte increments. Compare the same entry offset modulo 64. Other instructions can still move relative to that entry.

| Bytes after numeric prefix | Package 507, ns | Specialized scanner, ns | Final scanner, ns |
| ---: | ---: | ---: | ---: |
| 16 | 101–107 | 121–136 | 114–129 |
| 64 | 118–148 | 163–172 | 139–147 |
| 2,048 | 714–1,843 | 1,277–1,869 | 808–1,185 |
| 16,384 | 5,014–14,054 | 9,354–14,128 | 5,572–8,724 |

The [string field loop](../src/scan.npk) checks the remaining width once per eight bytes and the delimiter before every subsequent load. It reduced the 2,048-byte time by 36–55% against the specialized scanner at all four placements. Relative to package 507, the change ranged from 56% faster to 66% slower. The 16-byte case still cost 7–24% more than package 507 at matching placements. A follow-up should isolate the fixed cost of parsing the two numeric fields and the locale lookup. Repeat the placement sweep before attributing any improvement to a compiler change.

## N23 — Lua, small heap spans and checked shift loops

**A library bottleneck and a compiler tuning case.** With the static [Lua 5.4.7 build](../docs/testing.md#static-lua), the portable language suite spent about 21 of 34 CPU seconds inside `constructs.lua` on the first GCC O2 run. The test creates tables of expressions, compiles each expression and checks its value. The [allocator](../src/heap.npk) originally searched a single list for 64, 80, 96 and 112 byte spans including headers. Many short-lived objects leave holes too small for the next request. With three extra list heads each of these four sizes can go straight to a fit or a larger class. The existing 48-byte class, logarithmic classes from 128 bytes on, coalescing and one-spare-arena rule remain.

[The allocator regression](../tests/heap.c) frees a 96-byte span and then a 112-byte span separated by live allocations. It requests the two sizes in ascending order. At `36e587e` the first request took the 112-byte span. The new policy reuses both exact addresses. This is a private allocation policy test. Portable callers must never depend on reuse order.

### Portable language suite

[The full run](lua_suite.py) repeats the same portable `all.lua` checks as the GCC O2 gate. See [test selection and the musl locale difference](../docs/testing.md#static-lua). One warm-up and seven measured runs per library on logical CPU 2 rotated the order. [The samples](2026-12-31-lua-suite.csv) retain Lua's own CPU seconds, random seeds and choice of constant expression. This shared VM was also compiling other projects, and Lua draws a different seed per process. Repeat on a quiet second machine before generalizing.

| Library | Median CPU seconds | Range |
| --- | ---: | ---: |
| npklibc | 10.28 | 10.04–10.54 |
| glibc | 9.55 | 9.08–10.72 |
| musl | 8.80 | 8.52–9.71 |

The median was 7.6% above glibc and 16.8% above musl. This misses our 10% target against the faster reference. Next isolate the repeated stack unwinds and memory pressure in `errors.lua`, which accounted for about six seconds on one post-change run.

### Lua workloads and allocator controls

The [Lua benchmark](lua_bench.lua) sets the seed pair to 4 and 0 before the upstream expression workload. Its other tests join two strings 50,000 times and read 100,000 decimal numbers from a temporary file. [The driver](lua_bench.py) checks the selected branch, success marker, sums and record counts. The allocator controls use [bytes.c](bytes.c), including 500,000 replacements among 96 slots. Use one warm-up and seven measured rounds, rotating the starting library. The Lua tests use process CPU time and the C controls use thread CPU time. Keep timing outside CI.

```sh
scripts/test.sh
scripts/bench.sh
source scripts/common.sh
base=$(mktemp -d build/bench/lua-before.XXXXXX)
git archive 36e587e | tar -xf - -C "$base"
ln -s "$PWD/.tools" "$base/.tools"
"$base/scripts/build.sh" -O2
taskset -c 0 python3 research/lua_bench.py --previous "$base/build/O2/libc.a"
taskset -c 2 python3 research/lua_suite.py
research/free_walks.sh "$base/build/O2" build/O2
objdump -d --disassemble=npk.span.select_early build/bench/span-O2.o
objdump -d --disassemble=npk.span.select_late build/bench/span-O2.o
```

[Raw CPU samples](2026-12-31-lua.csv) on 2026-12-31 used logical CPU 0 on an Intel Xeon Gold 6146 guest, Linux 7.0.0-56, GCC 15.2.0, LLVM 20.1.8, Nitpick `2ab8d2c4`, glibc 2.43 and musl 1.2.5. All interpreters use static C17 builds with `-O2 -fno-builtin`. The previous column relinks the same npklibc caller object against the archive before the bin change. These are medians, including the interpreter cost. Unstripped interpreter sizes were 619,432 bytes for npklibc, 1,572,400 for glibc and 427,272 for musl.

| Operation | Previous | npklibc | glibc | musl |
| --- | ---: | ---: | ---: | ---: |
| `constructs.lua`, seconds | 25.125 | 1.561 | 1.235 | 1.965 |
| Lua concat 2,047 bytes, ns | 931.66 | 942.24 | 556.20 | 2,090.68 |
| Lua concat 2,048 bytes, ns | 943.28 | 939.38 | 556.12 | 1,481.84 |
| Lua concat 2,049 bytes, ns | 927.12 | 940.64 | 559.78 | 1,490.38 |
| Lua read one number, ns | 303.68 | 310.95 | 229.22 | 257.69 |
| Allocate and free 8 bytes, ns | 19.20 | 19.31 | 6.03 | 280.91 |
| Allocate and free 2,048 bytes, ns | 18.63 | 19.10 | 23.25 | 221.39 |
| Allocate and free 65,536 bytes, ns | 19.40 | 20.98 | 24.66 | 14,285.84 |
| Mixed replacement, ns | 58.69 | 63.50 | 69.66 | 549.15 |

A [separate count](free_walks.sh) instruments a copy of the generated IR at the one right-link traversal in `take`. It counts every free span rejected as too small. One run counted 1,454,812,173 before the split and 390,984 after. A second experiment with a counter directly in the Nitpick heap state gave 1,459,587,910 and 391,015. Exact counts vary with object layout. Neither instrumented object goes into the measured archive.

The expression test fell from 22.91–26.69 s to 1.50–1.76 s. Glibc took 1.18–1.45 s and musl 1.81–2.16 s. Decimal reads and tiny allocations still trail glibc.

Lua owns its strings. Its timings stayed near 940 ns across the three adjacent lengths. In the [separate runtime check](2026-12-31-lua-rt.csv), the [Nitpick concatenation boundary](#n01--the-string-construction-boundary) is still visible at this pin. The elapsed medians were 1,888, 1,780 and 11,266 ns for 2,047, 2,048 and 2,049 output bytes on CPU 1. Repeat this check when the string builder is available.

There is a cost. The mixed median increased 8.2%, from a range of 57.92–60.63 ns to 61.02–65.06 ns. The 64 KiB median rose 8.1% with overlapping ranges. Extending exact classes to 256, 512 or 1,024 bytes or caching the bin index in a free block gave no consistent advantage across the controls. Keep the smallest split for the large improvement on a real application and revisit the mixed workload before changing the allocator for threads.

### Optimization reproducer

[span.npk](span.npk) checks both calculations against independent thresholds for all 16,382 aligned spans from 48 through 262,144 at O0 and O2. Inspect the two `select_*` entry points. Both helpers count shifts with a checked `decreases` clause. When the small case returns early, the optimized wrapper still shifts in a loop and checks progress. Selecting it after the loop lets LLVM emit `llvm.ctlz.i64` and x86-64 `bsrq` after inlining. The small case executes zero loop iterations either way. The heap keeps both the termination check and a minimum-size check. Recheck the two wrappers and rerun the mixed trace on compiler upgrades. Prefer the clearer early return if code generation and timings converge.

## N24 — static TLS

[Package 601](../docs/abi.md#static-thread-local-storage) introduces a checked setup path and a short access path. The original startup left static TLS uninitialized even with a valid segment from LLD or npkld. [This fixture](../tests/tls.c) now observes the same fresh values and zero tail on the original thread and each worker. See the [linker note](../docs/testing.md#static-thread-local-storage) for the large-alignment glibc control.

Run `python3 research/tls.py` after `scripts/test.sh` with LLVM 20 on PATH, or run `scripts/bench.sh`. The [driver](tls.py) rotates the programs, discards one warm-up and records [seven trials](2026-12-31-tls.csv) on CPU 0 of the same KVM guest as N01. This run used Linux 7.0.0-56, Xeon Gold 6146, GCC 15.2 at O2, LLVM 20.1.8, Nitpick 2ab8d2c4, glibc 2.43 and musl 1.2.5. Every caller uses freestanding mode with builtins and stack protection disabled. The separate compiler canary probes in CI enable protection.

| Median thread CPU time in ns per operation | npklibc | glibc | musl |
| --- | ---: | ---: | ---: |
| Increment a volatile TLS int | 1.446 | 1.438 | 1.438 |
| Look up errno and increment it | 1.599 | 1.599 | 1.576 |

The [caller](tls.c) verifies the final counts after ten million increments per loop. The first loop uses direct FS-relative loads and stores. The second calls through a volatile function pointer so GCC cannot move the lookup out of the loop. Inspect `objdump -d --disassemble=main build/bench/tls/glibc` and the other two executables to check for one indirect call per iteration. Both measurements were within 1.5% of the faster reference. The trial ranges overlap.

The private create/release measurement includes mapping, guard protection, image initialization, endpoint checks and unmapping. It excludes stack allocation and scheduling a worker. It takes 3,000 samples per trial through 4 KiB and 500 at 64 KiB. Empty records took 10.23 µs per pair. The medians for 2,047, 2,048 and 2,049 initialized bytes were 10.74, 10.67 and 10.55 µs. This path copies bytes without constructing a Nitpick string. The 4 KiB and 64 KiB cases took 12.96 and 48.92 µs. Measure stack and record ownership together when adding pthreads.

For the [shout example](../examples/shout.c), link the same GCC O2 freestanding object with the matching startup and archive at `6871cc5` and after 601, using `ld.lld -static --gc-sections`. GNU `size` reports text growing from 3,783 to 5,949 bytes, data unchanged at 12,984 and BSS from 1,724 to 1,768. With `strace -e mmap,mprotect,arch_prctl,munmap`, both versions make one call each to mmap, mprotect and arch_prctl. The [C++ example](../examples/tls.cpp) adds one of each for the guarded TLS mapping and a separate mmap/munmap pair for destructor entries.

The [standalone string control](2026-12-31-tls-rt.csv) still shows the [N01 boundary](#n01--the-string-construction-boundary) at this pin. Elapsed time per concatenation was 2.46, 2.81 and 13.70 µs for 2,047, 2,048 and 2,049 output bytes on CPU 0. All seven 2,049-byte samples exceeded every 2,048-byte sample. Compare within this control when the string builder is available. Its clock and workload differ from the TLS test.

## N25 — pthread lifecycle

[Package 602](../docs/abi.md#pthread-lifecycle) adds a [C microbenchmark](pthreads.c) for short-lived workers and thread-specific data. [Raw results](2026-12-31-pthreads.csv) come from CPU 0 of the same Xeon Gold 6146 guest as N24, Linux 7.0.0-56, GCC 15.2 at O2, LLVM 20.1.8, Nitpick 2ab8d2c4, glibc 2.43 and musl 1.2.5. Each program inherits one logical CPU. The [driver](pthreads.py) rotates library order, discards a warm-up and records seven trials with a monotonic wall clock. Each trial checks 1,000 sequential create-and-join pairs and two million operations per access loop. Volatile function pointers force repeated identity and lookup calls. The set/get loop alternates two distinct addresses and verifies each result.

| Median per operation | First npklibc | Current npklibc | glibc | musl |
| --- | ---: | ---: | ---: | ---: |
| Create and join, µs | 60.60 | 42.27 | 32.62 | 47.79 |
| Self, ns | 1.44 | 1.40 | 1.42 | 1.42 |
| Get a bound key, ns | 3.10 | 2.32 | 2.24 | 1.69 |
| Set and get, ns | 6.50 | 5.56 | 4.60 | 3.98 |

The first [implementation](https://github.com/shaglama/npklibc/commit/19b0d2f193862435ef74ac89b2d7df3873339a33) mapped both the stack and TLS on every creation. In a separate trace with `strace -f -c -e mmap,mprotect,munmap,madvise,clone,clone3,futex,rt_sigprocmask,arch_prctl build/bench/pthreads/npklibc`, 1,000 pairs produced 2,003 mappings, 2,002 protection calls and 2,000 unmaps, including startup. Keeping one guarded pair and discarding both writable ranges after kernel exit reduced those counts to 5, 4 and 0, with 2,000 calls to madvise. The cost is up to one default stack and a small TLS mapping in virtual address space. The [reuse test](../tests/thread_limits.c) checks the retained addresses, zeroed memory, initialized data, distinct IDs and lifetime under memory pressure.

The median fell 30%. On this machine the short-lived worker ran about 12% faster than musl and 30% slower than glibc. This workload includes thread creation, kernel scheduling and waiting. It says little about throughput on multiple cores. The key lookup now checks the fixed index range and compares the generation directly. Only a live generation can be stored alongside a non-null binding. This removed redundant checks while retaining Nitpick's checked indexing. Lookup and set/get remain over 35% slower than musl. Recheck those paths before tuning shared synchronization, especially the first-set allocation and the cost of reusing stacks under contention.

Run `scripts/bench.sh` for current measurements. To include the pre-optimization control, save the O2 archive and matching startup object built at `19b0d2f` together, then run `python3 research/pthreads.py --base DIRECTORY` from the current checkout with the usual LLVM tools on PATH and the reference libraries prepared. The driver relinks the same caller object with both pairs.

## N26 — pthread synchronization

[Package 603](../docs/abi.md#pthread-synchronization) adds a [synchronization workload](sync.c) to the [pthread driver](pthreads.py). Measurements use the Xeon Gold 6146 guest, Linux 7.0.0-56, GCC 15.2 at O2, LLVM 20.1.8, Nitpick 2ab8d2c4, glibc 2.43 and musl 1.2.5. The driver uses static executables, pins the allowed logical CPUs, rotates the order, drops one warm-up and saves seven trials in nanoseconds. The main thread and its worker share that mask. With two CPUs available the scheduler decides their placement.

Before the first measurement, the caller starts and joins a worker to put each library into its multithreaded state. It uses one million calls for the individual operations. A normal or recursive pair acquires and releases a free mutex. A nested pair locks and unlocks a recursive mutex already held once. The caller checks that a busy trylock returns `EBUSY`, that the initializer ran once and that each of 5,000 condition round trips produced a reply. For the counter, both threads add 500,000 times each under the same mutex. The main thread checks the sum after joining its peer. That time includes the start signal and final join.

The [one-CPU samples](2026-12-31-sync.csv) use CPU 0. The [two-CPU samples](2026-12-31-sync-2cpu.csv) allow CPUs 0 and 1. The first npklibc column uses [the initial implementation](https://github.com/shaglama/npklibc/commit/ab57b18244195095cff0e00e4ced338d8944ab0b). Both npklibc executables link the same C object. The benchmark uses only public operations and zero initializers common to both builds.

Each cell gives the median (minimum–maximum) in ns, except for round trips in µs. The [timer](timer.h) reads monotonic elapsed time.

| CPUs | Operation | First npklibc | Current npklibc | glibc | musl |
| ---: | --- | ---: | ---: | ---: | ---: |
| 1 | Normal pair | 18.98 (16.22–19.26) | 15.09 (12.94–15.56) | 16.39 (13.83–16.81) | 15.28 (13.07–15.78) |
| 1 | Busy trylock | 7.56 (6.29–7.88) | 2.51 (2.21–4.64) | 2.68 (2.37–2.82) | 7.61 (6.51–7.88) |
| 1 | Signal, empty queue | 13.77 (11.53–14.12) | 2.09 (1.81–3.91) | 1.54 (1.31–1.58) | 17.26 (15.01–18.05) |
| 1 | Completed once | 5.11 (4.07–6.49) | 2.33 (1.92–4.21) | 1.54 (1.30–1.61) | 2.35 (2.00–2.44) |
| 1 | Recursive pair | 32.48 (27.26–33.53) | 23.87 (19.72–24.57) | 19.32 (16.38–19.79) | 23.89 (20.08–24.43) |
| 1 | Nested pair | 8.45 (7.04–8.70) | 8.40 (7.17–11.68) | 4.81 (3.92–4.97) | 11.16 (10.28–11.27) |
| 1 | Condition round trip, µs | 20.30 (17.00–20.49) | 15.48 (13.71–16.26) | 11.30 (9.55–11.91) | 12.77 (10.99–13.12) |
| 1 | Shared increment | 17.68 (14.89–18.11) | 15.20 (13.08–15.51) | 16.75 (14.20–17.30) | 15.11 (12.58–15.55) |
| 2 | Normal pair | 16.29 (16.12–16.76) | 13.06 (12.81–15.47) | 14.09 (13.87–14.16) | 13.03 (12.87–13.14) |
| 2 | Busy trylock | 6.47 (6.35–6.58) | 2.17 (2.11–2.57) | 2.34 (2.30–2.48) | 6.50 (6.41–6.56) |
| 2 | Signal, empty queue | 11.95 (11.74–12.01) | 1.88 (1.77–2.16) | 1.30 (1.27–1.32) | 15.28 (14.84–16.34) |
| 2 | Completed once | 4.41 (4.31–4.47) | 2.02 (1.94–2.30) | 1.30 (1.26–1.32) | 1.99 (1.95–2.09) |
| 2 | Recursive pair | 27.93 (27.09–28.35) | 20.48 (20.06–24.48) | 16.49 (16.23–16.77) | 20.34 (19.57–22.99) |
| 2 | Nested pair | 7.26 (7.09–7.73) | 7.29 (6.92–8.75) | 4.22 (4.08–4.73) | 9.40 (9.05–9.94) |
| 2 | Condition round trip, µs | 18.19 (12.93–21.53) | 19.58 (13.09–20.52) | 17.19 (13.43–19.76) | 19.78 (11.59–20.80) |
| 2 | Shared increment | 48.53 (44.54–64.05) | 41.38 (39.82–49.64) | 44.59 (40.21–48.34) | 73.40 (68.66–111.98) |

The normal pair took about 20% less time than the first implementation on each mask. Its median was within 2% of musl on both. The shared increment took 15% less time with two CPUs available, but the range overlaps glibc's. Busy trylock, completed once and an empty signal had the largest relative improvements. On CPU 0, glibc still spent 0.54 ns less per empty signal and 0.79 ns less per completed once. The recursive pair was within 1% of musl but took 24% longer than glibc. Nesting barely changed and costs about 75% more than glibc. Check the generated code for repeated owner and type checks on that path before tuning the next family of locks.

The one-CPU round trip improved 24% but still took 37% longer than glibc and 21% longer than musl. With two CPUs available the median went the other way, up 8% relative to the first implementation. All four ranges overlap substantially there. These are elapsed times on a virtual machine. Thread placement, scheduling and the cost of parking the threads all enter the result. Repeat with each peer pinned separately and count waits that actually sleep before attributing the difference to the queue.

**Implementation.** The first version used distinct sequentially consistent stores for the owner ID and the lock. The generated code used extra exchanges on x86-64. Storing the owner and a contention bit in one word avoids those exchanges. No memory ordering was weakened. A busy normal trylock and an empty signal now start with an atomic read. Completed once calls bypass the slow callback frame. A signal releases the private queue lock before issuing the last wake. This leaves less work for a newly runnable thread that needs the same lock. A wake uses only the numeric address as a futex key. A waiter always checks its own selection flag. GNU `size` reports 17,992 bytes of text for the linked synchronization benchmark, up 192 bytes. Data and BSS are unchanged.

Run `scripts/bench.sh` for current single-CPU results. To compare with the earlier implementation, build it at O2 at `ab57b18`, save its `libc.a` and matching `crt1.o` in one directory, rebuild the current version, and use the following commands after preparing the reference libraries.

```sh
source scripts/common.sh
python3 research/pthreads.py --sync --base DIRECTORY
python3 research/pthreads.py --sync --cpus 2 --base DIRECTORY
```

### Conditional allocation in a split-stack function

**Tool and adapter interaction.** A first attempt to put the once frame only on the slow branch made the O0 link fail with an undefined `__morestack_allocate_stack_space`. [This standalone IR](once-frame.ll) reduces the difference to where a 16-byte `alloca` appears. With LLVM 20.1.8 both O0 and O2 request the extra helper for `conditional`. The fixed entry-block case requires only the usual `__morestack` check in addition to the external callback. The behavior reproduces without Nitpick input.

```sh
source scripts/common.sh
mkdir -p build/bench
for level in O0 O2; do
    opt "-$level" -disable-simplify-libcalls research/once-frame.ll -o "build/bench/frame-$level.bc"
    llc "-$level" -filetype=obj -relocation-model=static "build/bench/frame-$level.bc" -o "build/bench/frame-$level.o"
    objdump -dr "build/bench/frame-$level.o" | grep -E '<(conditional|fixed)>:|R_.*__morestack'
done
```

The [adapter](../src/x86_64/pthreads.ll) now allocates the frame in the entry block of a separate slow function and retains stack checks on both functions. [The object checks](../tests/run.py) reject extra undefined symbols at both levels. [The nested retry test](../tests/sync_retry.c) checks frame lifetime when an initializer exits. Revisit the separate function if both optimization levels can lower the conditional case without dynamic allocation support.

## N27 — locks, barriers and semaphores

[Package 604](../docs/abi.md#locks-barriers-and-semaphores) uses an [eight-operation workload](primitives.c) with the [pthread driver](pthreads.py). This is the Xeon Gold 6146 KVM guest from N26, Linux 7.0.0-56, GCC 15.2 at O2, LLVM 20.1.8, Nitpick 2ab8d2c4, glibc 2.43 and musl 1.2.5. Other builds shared the guest. Scheduling and CPU frequency affect these elapsed times. Compare variants within a run.

The initial column uses [9c7b7e1](https://github.com/shaglama/npklibc/commit/9c7b7e1fe468df7bf0cdeb115596756f9fed4e93). Rebuilding that version reproduced the saved archive and startup object byte for byte. The driver links the same npklibc caller object twice. It reserves the current 16 bytes for a barrier, enough for the original 12-byte layout. Both implementations initialize their own state through the public API. Each static program starts a C worker and meets it at a barrier before measurement. The driver rotates execution order, drops one warm-up and records seven trials per library. We ran each placement twice.

- Each local loop checks 500,000 successful lock and unlock pairs, failed write tries under a read lock, or semaphore post and wait pairs. The C mutex uses `mtx_plain`.
- A semaphore round trip posts one request and consumes one reply. The main thread and its peer then enter the same barrier once per round. Both loops run 4,000 times. The serial results across the two threads must sum to 4,000.
- The [one-CPU trials](2026-12-31-primitives.csv) use CPU 0. With [two CPUs](2026-12-31-primitives-2cpu.csv) both threads may run on either CPU 0 or 1. The [split trials](2026-12-31-primitives-pinned.csv) bind the main thread to CPU 0 and the peer to CPU 1 before setup ends. The repeats use the same setup for [one CPU](2026-12-31-primitives-repeat.csv), [two CPUs](2026-12-31-primitives-2cpu-repeat.csv) and [split workers](2026-12-31-primitives-pinned-repeat.csv). All six files include all eight operations.

Times are the median (minimum–maximum) of the 14 individual samples in ns per operation except where marked µs. The guest had 16 logical CPUs and more runnable tasks than CPUs at the start of both sets.

| Operation | CPUs | Initial npklibc | Current npklibc | glibc | musl |
| --- | --- | ---: | ---: | ---: | ---: |
| Read pair | 1 | 19.57 (18.59–26.91) | 15.66 (15.18–19.41) | 16.36 (15.48–24.75) | 19.60 (17.57–43.33) |
| Write pair | 1 | 20.26 (16.94–33.26) | 17.69 (16.94–23.56) | 25.54 (23.53–36.15) | 15.92 (15.34–37.57) |
| Busy write try | 1 | 2.04 (2.04–2.67) | 1.57 (1.54–1.68) | 2.09 (2.08–4.41) | 6.65 (6.52–18.65) |
| Spin pair | 1 | 15.31 (15.11–35.16) | 18.32 (15.16–22.95) | 7.17 (7.01–10.01) | 17.33 (15.73–44.17) |
| C mutex pair | 1 | 13.09 (12.99–31.87) | 13.21 (13.05–21.49) | 20.27 (16.52–23.21) | 14.65 (13.08–41.20) |
| Post and wait | 1 | 23.67 (18.55–26.92) | 19.75 (16.69–23.97) | 18.79 (16.72–22.84) | 20.50 (17.73–42.68) |
| Semaphore round trip, µs | 1 | 6.30 (5.26–14.15) | 6.59 (5.23–7.39) | 6.59 (5.55–7.66) | 5.78 (5.09–20.74) |
| Semaphore round trip, µs | 2 | 12.16 (5.27–25.89) | 8.90 (5.25–22.36) | 6.25 (5.53–25.32) | 6.47 (5.06–23.88) |
| Semaphore round trip, µs | split | 21.39 (12.13–26.49) | 10.53 (2.16–23.85) | 20.95 (14.85–30.90) | 17.56 (2.71–27.51) |
| Barrier round, µs | 1 | 5.29 (4.99–7.58) | 6.23 (5.37–9.73) | 6.55 (5.49–7.45) | 5.09 (4.40–14.95) |
| Barrier round, µs | 2 | 11.37 (4.99–22.29) | 6.60 (1.44–22.15) | 6.55 (5.46–11.66) | 5.72 (4.38–15.77) |
| Barrier round, µs | split | 21.76 (14.36–27.14) | 12.48 (1.11–30.32) | 10.59 (7.59–16.18) | 6.74 (0.94–15.45) |

An uncontended read or write now tries a single compare-exchange before entering the common acquisition path. The median read pair took 20% less time than the initial implementation and was within 5% of glibc. A write pair took 13% less time than initially but still took 11% longer than musl. An untimed wait can take an available token directly. The post and wait pair improved 17% and ended within 6% of both references. The spin pair took 20% longer than initially, despite unchanged spin lock source and the same unlock instructions. Both versions had minima near 15 ns. The glibc maximum was only 10.01 ns. See [spin unlock ordering](#spin-unlock-ordering) below.

**Worker placement.** On one CPU, the barrier cost 18% more than initially and 22% more than musl. The semaphore round trip cost 5% more than initially and 14% more than musl. With both CPUs allowed, the semaphore round trip took 42% longer than glibc. With separate pins, both npklibc handoffs improved over the initial implementation in both sets. The pinned barrier still took 85% longer than musl in the pooled data. The current pinned barrier median moved from 6.42 to 21.36 µs between sets, and the semaphore round trip moved from 7.99 to 19.69 µs. Repeat on an idle machine before drawing conclusions about rankings. Test a shorter polling budget for one runnable worker and measure CPU time as well as elapsed time.

GNU `size` reported 19,062 bytes of text for the linked benchmark, up 632 bytes. Data and BSS were unchanged. Running `taskset -c 0,1 strace -qq -f -c -e futex` on each split binary counted 23,688 and 22,220 futex calls for the initial implementation against 3,425 and 1,018 for the current one. This includes startup, both workloads and join. Tracing changes scheduling, and a futex call can return without sleeping.

The initial barrier slept on changes of phase and always issued a wake at the end of both arrival and departure. The current barrier records the need for a wake in the low bit. It polls briefly for a change, then atomically marks that bit before asking the kernel to compare and sleep. The last arrival and last departure each wake only when the bit was set. An untimed semaphore wait can poll before registering when the count and waiter list are both empty. Timed waits go straight to the deadline path.

In an exploratory run, polling up to 4,096 times before every sleep improved the two-CPU barrier median from 13.12 to 0.55 µs but worsened the one-CPU median from 5.52 to 9.28 µs. These exploratory runs predate the initial rendezvous in the driver. The 256-, 1,024- and 4,096-load trials let the scheduler place both threads within the chosen CPU mask. A miss now suppresses polling for about seven waits on the same object. This limits wasted work when only one worker can run. For example, the 0.55 µs median included individual trials from 0.28 to 9.35 µs. The table above measures the final version.

Run `scripts/bench.sh` for the ordinary one-CPU measurements. For the original control, save the O2 archive and matching startup object built at `9c7b7e1` together in one directory. After rebuilding the current checkout with the reference libraries prepared, run the following commands.

```sh
source scripts/common.sh
python3 research/pthreads.py --primitives --base DIRECTORY
python3 research/pthreads.py --primitives --base DIRECTORY --cpus 2
python3 research/pthreads.py --primitives --base DIRECTORY --cpus 2 --separate
```

### Spin unlock ordering

**Language and target interaction.** The [spin lock](../src/thread_barrier.npk) uses an atomic store to release ownership. The [standalone probe](spin_unlock.npk) produces a sequentially consistent store and x86-64 `xchg` even without a libc adapter. The pinned [Nitpick type reference](https://github.com/alternative-intelligence-cp/nitpick/blob/2ab8d2c4b258d516400371dc8211d513b915d3cf/meta/specs/TYPE_REFERENCE.md) specifies sequential consistency for high-level atomic methods. GCC emits the same exchange for a sequentially consistent store, while its release control uses `mov`. In the linked glibc program, `__pthread_spin_unlock` uses a store. The musl program has a store and a locked operation on the stack. These instruction sequences help explain the pair timings. The benchmark also includes acquisition and checks.

```sh
source scripts/common.sh
mkdir -p build/bench
.tools/npk/npkc research/spin_unlock.npk --extra-picky=no-wildx -o build/bench/spin.ll
grep 'store atomic i32 0' build/bench/spin.ll
opt -O2 build/bench/spin.ll -o build/bench/spin.bc
llc -O2 -filetype=obj build/bench/spin.bc -o build/bench/spin.o
objdump -d --disassemble=npk.spin_unlock.clear_word build/bench/spin.o
gcc -O2 -ffreestanding -xc -c -o build/bench/spin-c.o - <<'C'
void seq(int *p) { __atomic_store_n(p,0,__ATOMIC_SEQ_CST); }
void rel(int *p) { __atomic_store_n(p,0,__ATOMIC_RELEASE); }
C
objdump -d build/bench/spin-c.o
```

Keep the Nitpick store. If the compiler exposes release stores, compare this probe, the spin pair and the contended [shared counter](../tests/shared_sync.c) again. Verify the [ordering tests](../tests/atomics.c) and review synchronization with every acquisition path before changing the order.

## N28 — cancellation and shared state

[Package 605](../docs/abi.md#cancellation-and-fork) adds real stream ownership, cancellation points and synchronization for [shared library state](../docs/abi.md#shared-library-state). The [workload](shared.c) parks a peer on a semaphore so every library has created a second thread. Only the main thread uses the measured services. These numbers measure uncontended costs. See [the tests](../docs/testing.md#cancellation-and-shared-state) for contention and cancellation during a wait.

We used CPU 0 of a 16-CPU Xeon Gold 6146 KVM guest, Linux 7.0.0-56, GCC 15.2 at O2 with builtins disabled, LLVM 20.1.8, Nitpick 2ab8d2c4, glibc 2.43 and musl 1.2.5. Other builds shared the guest. The [driver](pthreads.py) rotates the order of four static executables, discards a warm-up and records seven trials. Each row reports median (minimum–maximum) of 14 samples across two runs in **ns of calling thread CPU time** per operation. Each loop runs 300,000 times. The file checks cover the length and one byte from each of three sections. The final flush and readback fall outside the timers. Environment size and key position are fixed.

### Cost of synchronization

The [first run](2026-12-31-shared-base.csv) and [repeat](2026-12-31-shared-base-repeat.csv) use [604](https://github.com/shaglama/npklibc/commit/1493d5c80296a8008143b602990cfba515d9f2f8) as `base`. Both npklibc binaries use the same C object, each with its matching startup and archive. The 604 stream pair only adjusted a depth counter. Its allocator and environment had no mutual exclusion.

| Operation | 604 | 605 | glibc | musl |
| --- | ---: | ---: | ---: | ---: |
| Allocate and free 64 B | 31.34 (30.95–34.07) | 49.61 (49.01–52.67) | 7.06 (7.00–7.54) | 150.01 (147.21–155.49) |
| Allocate and free 2,049 B | 26.82 (26.51–29.44) | 44.67 (44.08–48.50) | 41.09 (40.80–42.98) | 228.25 (223.21–242.12) |
| Environment lookup | 24.18 (23.39–26.37) | 35.73 (35.42–38.22) | 7.24 (7.17–7.57) | 33.17 (31.90–36.33) |
| MB_CUR_MAX | 1.32 (1.29–2.11) | 1.56 (1.55–2.77) | 1.06 (1.03–1.08) | 1.82 (1.70–3.60) |
| Stream lock and unlock | 2.37 (2.32–2.44) | 15.07 (14.93–16.11) | 13.52 (13.29–13.87) | 16.96 (16.90–19.69) |
| Buffered fputc | 14.34 (14.23–17.68) | 18.97 (18.82–20.57) | 16.33 (16.20–19.73) | 17.64 (17.54–18.56) |
| Unlocked byte | 14.48 (14.32–22.16) | 6.81 (6.75–8.69) | 2.56 (2.38–3.10) | 2.98 (2.82–4.48) |
| Write 64 B | 81.31 (79.87–92.81) | 86.27 (85.61–99.82) | 68.71 (67.93–81.45) | 121.24 (120.20–129.60) |

Allocation and free now take about 18 ns more per pair at both sizes. The [arena paths](../src/heap.npk) each take a lock. The 2,049-byte pair finished within 9% of glibc. At 64 bytes glibc still took one seventh of our time. Both sizes were faster than musl here. The sizes exercise the C allocator. The [Nitpick string construction probe](concat.npk) measures a different cost near 2,048 bytes.

The environment lookup grew by 48% with serialization, within 8% of musl but almost five times the glibc time. The encoding query now loads a process snapshot, saves it at FS+176 and checks the thread selection at FS+184. Its median was 0.50 ns above glibc. Revisit bounded per-thread free lists with cross-thread release and memory-pressure tests. For environment reads, evaluate the cost of immutable snapshots and their lifetime before changing the [pointer contract](../docs/abi.md#shared-library-state).

### Stream tuning

The [tuning run](2026-12-31-shared-tuning.csv) and [repeat](2026-12-31-shared-tuning-repeat.csv) use the [first synchronized implementation](https://github.com/shaglama/npklibc/commit/7b3122309ef5fb5215954a668622d91d97c02a89) as `base`. This isolates the stream changes. The unit and sample count are the same as above.

| Operation | Initial 605 | Tuned 605 | glibc | musl |
| --- | ---: | ---: | ---: | ---: |
| Stream lock and unlock | 25.57 (25.44–26.03) | 15.06 (14.91–15.28) | 13.53 (13.33–13.84) | 17.01 (16.90–17.75) |
| Buffered fputc | 33.58 (33.38–34.65) | 18.89 (18.79–20.79) | 16.29 (16.19–17.72) | 17.73 (17.52–18.97) |
| Unlocked byte | 14.58 (14.38–16.76) | 6.80 (6.78–7.35) | 2.56 (2.40–3.13) | 2.97 (2.94–3.14) |
| Write 64 B | 91.36 (90.68–99.34) | 86.54 (85.55–92.80) | 69.94 (68.33–77.23) | 121.80 (120.28–127.88) |

- [Stream ownership](../src/stdio.npk) now shares a word with the wake bit. An uncontended pair uses one locked compare-exchange and one exchange. Only a recursive acquisition increments the counter. The private header shrank from 224 to 216 bytes. The lock pair took 41% less time, 11% more than glibc and 11% less than musl.
- On a byte-oriented descriptor stream already writing into a fully buffered region with room left, `fputc` can put the byte directly in the buffer. The ordinary call still acquires ownership and checks for cancellation after release. Its median fell 44%. The unlocked loop takes one explicit lock outside the timer. Its median fell 53%, still 2.65 times glibc. The 64-byte write improved 5% with overlapping ranges and remained 24% above glibc.
- Two unchanged operations also shifted. Environment and encoding took 6% and 21% longer in this comparison. The linked wrappers have the same instruction sequences after ignoring addresses. The cause remains open. Repeat with controlled code placement and an idle machine before attributing those changes to Nitpick or the stream code.

GNU `size` reported 134,473 bytes of text in the final program, up 6,968 from 604 and 168 from initial 605. Data and BSS totaled 105,800 bytes. Separate `strace -qq -f -c -e write,writev` runs counted 4,835 writes each for 604, 605 and glibc. Musl issued 18,233 vector writes and one write. These include the binary result record. A separate trace with futexes counted seven futex calls in the entire 605 run, including creation, semaphore handshakes and join. Tracing changes scheduling.

Run `scripts/bench.sh` for the current three-library comparison. To repeat either four-way comparison, save `build/O2/crt1.o` and `build/O2/libc.a` together at the indicated baseline commit. Rebuild the current version, prepare the reference libraries, then run this twice with the saved directory.

```sh
source scripts/common.sh
env -i PATH="$PATH" LC_ALL=C TZ=UTC NPK_MEASURE=K \
    python3 research/pthreads.py --shared --base DIRECTORY
```

## N29 — networking

[Package 606](../docs/testing.md#sockets-and-readiness) adds [numeric addresses](../src/inet.npk) and [Linux socket and wait calls](../src/net.npk). On this machine all six address conversions and all five socket and readiness measurements came within 10% of the faster reference or beat it. The exported `htonl` call was 0.24 ns slower than glibc. Its timing varied with the link layout.

### Address and socket timings

[The workload](network.c) calls `htonl` through the exported symbol. It parses and prints `192.0.2.135`, `2001:db8:45::abcd:1` and `::ffff:192.0.2.135` with a full-size output buffer. Each conversion loop has 250,000 iterations. Each of the other loops has 40,000 iterations. One send-receive pair transfers 64 bytes through a Unix stream. The idle epoll instance watches an empty socket. For the three ready waits a byte stays queued on the same socket. Each timeout is zero. This measures CPU time on one thread, with no network transit or scheduler handoff.

The host was a 16-CPU Xeon Gold 6146 KVM guest running Linux 7.0.0-56. We used CPU 0, GCC 15.2 at O2 with builtins disabled, LLVM 20.1.8, Nitpick 2ab8d2c4, glibc 2.43 and musl 1.2.5. Other builds shared the machine. The [driver](pthreads.py) rotates library order after every pass, discarding a warm-up for each. [First run](2026-12-31-network.csv) and [repeat](2026-12-31-network-repeat.csv) each supply seven samples per cell. The table gives the pooled median and range in nanoseconds. The last column is the tuned median relative to the smaller reference median. Negative values mean less time.

| Operation | [Initial](https://github.com/shaglama/npklibc/commit/ec715ec50f4944485de549aad152075805ea1e89) | [Tuned](https://github.com/shaglama/npklibc/commit/848ea0f373f5ad47bc225fc32c70cab6ca9b4382) | glibc | musl | vs faster |
| --- | ---: | ---: | ---: | ---: | ---: |
| `htonl` | 1.05 (1.03–1.92) | 1.29 (1.29–1.71) | 1.05 (1.03–1.22) | 1.37 (1.29–2.52) | +23.2% |
| `parse4` | 14.25 (14.05–26.27) | 13.38 (13.29–14.12) | 25.89 (25.59–27.70) | 14.22 (13.76–18.55) | -5.9% |
| `parse6` | 36.40 (36.13–70.12) | 32.85 (32.58–34.59) | 57.99 (57.66–67.04) | 76.91 (76.61–90.68) | -43.4% |
| `parse-mapped` | 36.96 (36.25–66.26) | 31.08 (30.36–32.98) | 59.64 (59.31–62.21) | 60.85 (59.43–70.42) | -47.9% |
| `print4` | 17.20 (16.16–33.04) | 8.14 (7.86–8.93) | 7.67 (7.44–8.17) | 480.83 (475.69–562.08) | +6.1% |
| `print6` | 35.10 (34.76–66.01) | 23.13 (22.68–24.46) | 27.09 (26.64–28.50) | 1,094.85 (1,051.68–1,242.69) | -14.6% |
| `print-mapped` | 31.92 (31.38–44.25) | 16.85 (16.43–18.10) | 29.57 (29.16–31.56) | 1,446.14 (1,388.00–1,685.37) | -43.0% |
| `send-recv` | 2,072.68 (2,019.60–2,528.38) | 2,039.37 (2,029.51–2,171.43) | 2,034.92 (2,010.53–2,187.08) | 2,143.08 (2,020.70–2,554.58) | +0.2% |
| `poll` | 734.91 (730.58–776.33) | 745.91 (732.07–773.90) | 731.39 (729.27–775.43) | 767.09 (731.76–903.53) | +2.0% |
| `select` | 833.46 (824.89–929.64) | 835.00 (824.08–976.91) | 832.89 (830.04–884.98) | 866.12 (825.84–972.44) | +0.3% |
| `epoll` | 754.36 (749.72–884.19) | 760.25 (751.08–883.33) | 753.36 (749.07–791.82) | 795.23 (761.28–897.83) | +0.9% |
| `idle-epoll` | 637.77 (634.65–686.34) | 642.15 (635.58–668.96) | 636.86 (632.82–676.39) | 677.83 (647.13–777.18) | +0.8% |

**What changed.** The initial wrapper called `__errno_location` even for successful conversions. Passing the existing thread pointer lets Nitpick set `Thread.code` only on errors. The first formatter always built text on the stack and copied it. The tuned version writes directly at capacities of at least 16 bytes for IPv4 and 40 for IPv6. Shorter buffers still stage the result and check the actual length including the terminator before copying. A 200-byte digit-pair table and a helper with fixed output offsets reduce the cost of each decimal octet. IPv6 formatting emits the words before and after the longest zero run separately, with a dedicated dotted suffix for mapped and compatible addresses. No general Nitpick string construction or allocator is involved.

The largest improvement was IPv4 output, down 52.7% to 8.14 ns. IPv6 output dropped 34.1% and mapped output 47.2%. The common [guard-page checks](../tests/inet.c) passed before and after these changes. The same inputs repeat within each timed loop. Vary the addresses, buffer sizes and readiness sets and rerun on a different CPU before extrapolating these figures to applications.

GNU `size` reported 17,163 bytes of text and 34,360 bytes of data plus BSS in the tuned binary, compared with 16,615 and 34,920 initially. The static glibc and musl binaries had 710,051 and 27,164 bytes of text respectively. Separate `strace -qq -c -e sendto,recvfrom,poll,ppoll,select,pselect6,epoll_wait,epoll_pwait,epoll_pwait2` runs counted 240,001 calls in each binary. Each used 40,001 sends including the ready byte, 40,000 receives, 40,000 polls, 40,000 selects and 80,000 epoll waits. Glibc used `pselect6` for select and musl used `epoll_pwait` for epoll waits.

### Byte-swap layout

The initial and tuned [32-bit swaps](../src/inet.npk) compile to the same five bytes, `89 f8 0f c8 c3` (`mov`, `bswap`, `ret`). The ordinary timed binaries put the call and function at different addresses. To isolate placement, [the layout probe](network_layout.py) relinks the same caller and archive eight times with 16 through 128 bytes of unexecuted padding. It verifies a fixed call address and checks the instructions at each new target. On logical CPU 3 the [seven-sample medians](2026-12-31-network-layout.csv) ranged from 1.084 to 1.524 ns. The call stayed at `0x201ad0`. Targets at offsets 32 and 48 within a 64-byte block were faster in both repetitions of that pattern. This establishes sensitivity to placement on this host. The underlying CPU mechanism remains open. Keep the ordinary link and repeat this probe after changing compiler, linker or CPU.

To reproduce after `scripts/build.sh -O2` and `scripts/reference.sh`, run the following from the repository root with LLVM 20 on PATH. For a paired comparison append `--base DIR` to the first command, where DIR contains the initial `libc.a` and matching `crt1.o`. The optional layout probe uses GNU binutils, LLD and the caller object produced by the first command. Select an available logical CPU if CPU 3 is unavailable.

```sh
python3 research/pthreads.py --network
taskset -c 3 python3 research/network_layout.py
```

## N30 — Vectors and messages

Batching four local datagrams reduced npklibc thread CPU time by **37.5%**, from 10.81 to 6.75 µs per group. Splitting a cached 4 KiB read into 1,024 pieces instead of eight increased time by about 15× on all three libraries. The largest npklibc gap to the faster reference across these 13 workloads was 2.3% for descriptor passing. The sample ranges overlap for differences this small. Repeat on other hosts before drawing conclusions about the wrappers.

**Method.** The [benchmark](vectors.c) uses static GCC 15.2 callers with `-O2 -fno-builtin -ffreestanding -fno-stack-protector -pthread`. The [library under test](https://github.com/shaglama/npklibc/commit/51469bb1c917ab8f156fc54512f5f15b8f7be63e) used Nitpick `2ab8d2c4` and LLVM 20.1.8 at O2. The references were glibc 2.43 and musl 1.2.5. The [driver](pthreads.py) pinned each binary to logical CPU 0 in a shared 16-vCPU KVM guest reporting Xeon Gold 6146 and Linux 7.0.0-56. Other builds were active. Each run rotated the libraries, discarded one warm-up per library and recorded seven samples of 10,000 iterations with the [thread CPU clock](timer.h).

- The file rows transfer 4,096 bytes at offset one in an unlinked temporary file. A suffix gives the element count. Both v2 calls use flags zero. The pipe row includes one eight-element write and read.
- The message rows send and receive four 1,024-byte Unix datagrams with two elements each. The batch row uses one call per direction. The rights row transfers a tag and a descriptor, requests close-on-exec at receipt and closes the copy.

The table pools [the first run](2026-12-31-vectors.csv) and [the repeat](2026-12-31-vectors-repeat.csv). Values are median thread CPU nanoseconds per iteration with minimum and maximum across all 14 samples. The last column is the percentage difference from the smaller reference median. A positive value means more CPU time.

| Operation | npklibc | glibc | musl | vs faster reference |
| --- | ---: | ---: | ---: | ---: |
| `pread` | 965.8 (935.4–1,021.9) | 971.6 (935.6–1,052.4) | 998.6 (977.3–1,081.9) | -0.6% |
| `pwrite` | 1,299.4 (1,259.6–1,379.7) | 1,283.2 (1,262.3–1,377.4) | 1,295.2 (1,261.2–1,370.9) | +1.3% |
| `preadv-1` | 1,026.3 (998.9–1,095.2) | 1,007.2 (995.2–1,117.9) | 1,054.0 (1,034.8–1,130.0) | +1.9% |
| `preadv-8` | 1,213.7 (1,194.1–1,289.0) | 1,201.1 (1,195.3–1,276.5) | 1,227.5 (1,211.6–1,346.5) | +1.1% |
| `preadv-9` | 1,264.4 (1,255.7–1,341.4) | 1,277.3 (1,253.5–1,342.8) | 1,284.5 (1,270.7–1,359.0) | -1.0% |
| `preadv-1024` | 18,014.0 (17,794.0–18,974.3) | 17,987.0 (17,736.9–18,259.2) | 17,931.3 (17,787.8–18,238.9) | +0.5% |
| `pwritev-8` | 1,515.6 (1,491.1–1,582.4) | 1,505.5 (1,497.1–1,579.3) | 1,519.6 (1,501.2–1,592.6) | +0.7% |
| `preadv2-8` | 1,212.5 (1,195.8–1,281.8) | 1,203.3 (1,196.1–1,264.3) | 1,231.2 (1,212.1–1,308.1) | +0.8% |
| `pwritev2-8` | 1,517.7 (1,499.3–1,745.5) | 1,508.0 (1,491.1–1,589.3) | 1,530.0 (1,496.9–1,582.1) | +0.6% |
| `pipe` | 2,079.4 (2,063.7–2,178.0) | 2,087.7 (2,060.4–2,202.1) | 2,097.0 (2,084.6–2,117.3) | -0.4% |
| `messages-4` | 10,813.7 (10,742.9–11,078.1) | 10,637.8 (10,521.4–10,986.6) | 10,642.2 (10,539.3–10,927.4) | +1.7% |
| `batch-4` | 6,753.2 (6,657.3–6,839.4) | 6,646.8 (6,590.1–6,806.3) | 8,647.1 (8,565.5–8,831.5) | +1.6% |
| `rights` | 3,924.5 (3,829.1–4,005.3) | 3,836.3 (3,758.4–4,009.9) | 3,895.7 (3,805.3–3,954.7) | +2.3% |

**System calls.** Batching saved 37.5% for glibc and 18.7% for musl. Separate traces counted 240,005 selected calls in both npklibc and glibc and 270,005 in musl. All three made 10,000 `recvmmsg` calls. For sending, npklibc and glibc made 10,000 `sendmmsg` and 50,000 `sendmsg` calls each. The pinned musl used 90,000 `sendmsg` calls, including four for each batch. Musl also routed zero-flag v2 calls through `preadv` and `pwritev`. GNU `size` reported 17,207 bytes of text for npklibc, 704,715 for glibc and 9,836 for musl in these static programs.

### The 2,048-byte boundary

The [size sweep](vector_sizes.c) reads the same bytes at offset one into unaligned storage, first with `pread` and then with eight or nine `preadv` entries. Each timed sample covers 4,096 reads. Across 12 sizes from zero through 1 MiB and three operations, the largest excess over the faster reference median was 4.1% on [logical CPU 0](2026-12-31-vector-sizes.csv) and 2.5% on [logical CPU 3](2026-12-31-vector-sizes-cpu3.csv). Both peaks occurred at 1 MiB. These are two logical CPUs in the same guest.

At the string boundary, npklibc read times changed less than 1% from 2,048 to 2,049 bytes on either CPU. The [separate concatenation probe](concat.npk) appended one byte to an existing Nitpick string. Its [median elapsed time](2026-12-31-vector-concat.csv) rose 6.75× at the same boundary. The table gives median nanoseconds. Read columns show thread CPU time on CPU 0 / CPU 3. Concatenation uses monotonic elapsed time on CPU 0 over 10,000 operations per sample. Compare changes within each column because the clocks and work differ.

| Bytes | `pread` | `preadv` with 8 entries | `preadv` with 9 entries | Nitpick concatenation |
| ---: | ---: | ---: | ---: | ---: |
| 2,047 | 900.3 / 878.4 | 1,139.9 / 1,116.0 | 1,214.5 / 1,188.5 | 1,600.8 |
| 2,048 | 908.4 / 878.5 | 1,145.2 / 1,117.7 | 1,210.9 / 1,188.5 | 1,754.2 |
| 2,049 | 900.3 / 881.8 | 1,140.1 / 1,120.5 | 1,217.3 / 1,180.5 | 11,833.1 |

The [file paths](../src/io.npk) take caller-owned C buffers directly. Keep the [boundary tests](../tests/vectors.c) and rerun both probes when the runtime or string builder changes. This experiment measures local, cached transfers. Disk latency, remote network behavior and contention require separate workloads.

To reproduce, put LLVM 20 on PATH and run the following after `scripts/build.sh -O2` and `scripts/reference.sh`. Save `build/bench/vectors/samples.csv` between repetitions and `build/bench/vector_sizes/samples.csv` between CPU selections. Choose available CPU numbers on the host. The trace runs outside the timing samples. The full [benchmark script](../scripts/bench.sh) also writes the `concat` rows to `build/bench/samples.csv`.

```sh
python3 research/pthreads.py --vectors
taskset -c 0 python3 research/pthreads.py --vector-sizes
cp build/bench/vector_sizes/samples.csv build/bench/vector_sizes/cpu0.csv
taskset -c 3 python3 research/pthreads.py --vector-sizes
for lib in npklibc glibc musl
do
    strace -qq -c -e pread64,pwrite64,preadv,pwritev,preadv2,pwritev2,readv,writev,sendmsg,recvmsg,recvmmsg,sendmmsg,close \
        "build/bench/vectors/$lib" >/dev/null
done
```

## N31 — Name resolution

The first numeric IPv4 lookup cost **184 ns** including address parsing, result allocation, validation and release. Parsing directly into the first address slot and clearing result padding in aligned words brought it down to **97 ns**. Numeric IPv6 fell from 206 to 118 ns. These are medians for [the original resolver](https://github.com/shaglama/npklibc/commit/5868cf1e3d0f17cd2c17f0387dda8d6a9ee22864) and [the revised resolver](https://github.com/shaglama/npklibc/commit/b7d2c859e0c6aa847ae314c9d6d0ff21b1c0d3d8) using the same caller on logical CPU 0. Both produced identical endpoint bytes in the [guard-page test](../tests/resolve_numeric.c).

The [benchmark](resolver.c) uses GCC 15.2 with `-O2 -fno-builtin -ffreestanding -fno-stack-protector -pthread`, static links, Nitpick `2ab8d2c4`, LLVM 20.1.8, glibc 2.43 and musl 1.2.5. The [driver](pthreads.py) rotates program order, discards one warm-up per program and saves seven samples using the [thread CPU clock](timer.h). This shared 16-vCPU KVM guest reported a Xeon Gold 6146 and Linux 7.0.0-56. Other builds ran concurrently.

- `lookup4`, `lookup6` and `mapped` make 50,000 TCP endpoint requests per sample for port 8080. The mapped case supplies an IPv4 literal and asks for IPv6 with `AI_V4MAPPED`.
- `reverse4` and `reverse6` time 50,000 calls to `getnameinfo` per sample with both numeric flags. Address setup, the final string check and release are outside the timed loop.
- `service` looks up `http/tcp` for a numeric IPv4 address. `port` looks up the TCP service for port 80. Each sample covers 1,000 calls with a warm filesystem cache and a 12,990-byte `/etc/services`. File contents, record position and system name-service configuration can change these figures. None of the workloads measures DNS latency.

The table shows median nanoseconds per operation with the sample range on [logical CPU 0](2026-12-31-resolver.csv). A positive difference means more CPU time than the faster reference. On [logical CPU 3](2026-12-31-resolver-cpu3.csv) the forward numeric operations again used 6.7–9.9% less CPU time than glibc. Reverse IPv4 cost 1.5% more, within overlapping sample ranges. Both CPUs belong to the same VM.

| Operation | npklibc | glibc | musl | vs faster reference |
| --- | ---: | ---: | ---: | ---: |
| `lookup4` | 96.8 (95.2–101.6) | 103.8 (102.1–104.6) | 503.5 (498.7–519.3) | -6.7% |
| `lookup6` | 117.9 (117.0–118.5) | 130.6 (129.9–148.6) | 481.0 (474.4–485.7) | -9.7% |
| `mapped` | 97.3 (95.9–100.2) | 104.7 (104.2–118.0) | 513.2 (503.9–519.3) | -7.1% |
| `reverse4` | 55.5 (55.0–56.5) | 54.8 (54.6–58.1) | 1,015.0 (1,009.7–1,019.4) | +1.3% |
| `reverse6` | 70.5 (69.8–76.7) | 72.5 (71.4–75.3) | 1,128.0 (1,125.4–1,133.0) | -2.7% |
| `service` | 9,909.3 (9,468.2–11,032.2) | 13,217.5 (12,582.8–14,715.2) | 43,258.2 (42,478.9–49,655.9) | -25.0% |
| `port` | 9,191.2 (8,827.3–11,005.3) | 12,896.2 (12,012.9–14,451.3) | 10,611.0 (10,032.6–12,764.2) | -13.4% |

### What changed in the generated code

The [publisher](../src/resolver.npk) allocates 80 bytes plus an optional canonical name. The initial `calloc` cleared the entire block a byte at a time. Calling the byte clear with a constant count still left a loop. The revised version initializes the first four fields directly and clears eight aligned 64-bit elements in a checked slice. LLVM emitted four 16-byte stores at O2. The canonical name, when present, is copied with its terminator. This change is local to the result layout. It keeps the ordinary heap and bounds checks.

A separate [five-build comparison](2026-12-31-resolver-stages.csv) on CPU 3 rotated the executables for ten measured rounds after a warm-up. The columns below give medians in ns. The largest change came from how the fixed record is initialized.

| Build | Change from previous row | IPv4 | IPv6 | Mapped |
| --- | --- | ---: | ---: | ---: |
| `base` | Original `calloc` and temporary address | 186.4 | 208.6 | 183.8 |
| `fixed` | `malloc` and `clear8(p,80i64)` | 168.9 | 189.4 | 168.5 |
| `direct` | Parse numeric literals into the first empty slot | 160.7 | 180.8 | 156.4 |
| [`words`](https://github.com/shaglama/npklibc/commit/c9c12eb02c3334bb764e19b84e52afd36433b4a3) | Clear eight words | 99.1 | 118.9 | 97.3 |
| `npklibc` | Preserve all legacy service aliases | 98.6 | 119.6 | 98.1 |

**Open questions.** The two file cases used 6.5–12.9% more CPU than `base` in the four-library runs, though both remained ahead of the reference medians. The five-build comparison showed only 1.5–1.7% more. The cause is unresolved. A separate trace counted 2,000 opens, 4,000 reads, 2,000 closes and zero sockets for npklibc. GNU `size` reported 48,423 bytes of text for npklibc, 960,049 for glibc and 68,558 for musl. Remeasure on a quieter machine with a fixed service file before changing file parsing or adding a cache.

Repeat the fixed byte clear on future compiler pins. Prefer the simpler clear when it generates comparable code, passes the [resolver tests](../docs/testing.md#name-resolution) and retains the measured cost. DNS messages and file snapshots use byte buffers.

**String builder comparison point.** The [standalone runtime probe](concat.npk) still reproduced [N01](#n01--the-string-construction-boundary) during this run. Appending one byte took a median 1,555.7 ns at both 2,047 and 2,048 output bytes, then 11,072.7 ns at 2,049 bytes, a **7.12×** jump. The [seven samples per size](2026-12-31-resolver-concat.csv) use monotonic elapsed time over 10,000 appends each. Compare a future builder with this probe using the same prefix lengths and suffix, clock and result checks. The resolver timings above use thread CPU time.

To reconstruct `fixed`, start from `base` and replace the publisher's `c_calloc(1i64,80i64+extra,h,@self.code)` with `c_malloc(80i64+extra,h,@self.code)`. Add `drop clear8(p,80i64);` just after handling a null result. To reconstruct `direct`, start from `words` and replace the two lines declaring and clearing `record` with the same byte clear. The five-build comparison relinked the same benchmark object against each build's startup and archive, starting in table order for warm-up and moving the first program to the end after each round.

For the four-library comparison, save `build/O2/libc.a` and `build/O2/crt1.o` from the original resolver together in `build/resolver-base`. Build the revised tree with `scripts/build.sh -O2` and prepare the references with `scripts/reference.sh`. The optional `--base` relinks the exact same npklibc caller. Choose logical CPUs available on the host.

```sh
taskset -c 0 python3 research/pthreads.py --resolver --base build/resolver-base
cp build/bench/resolver/samples.csv build/bench/resolver/cpu0.csv
taskset -c 3 python3 research/pthreads.py --resolver --base build/resolver-base
objdump -d -Mintel --disassemble=npk.resolver.publish build/bench/resolver/npklibc
size build/bench/resolver/npklibc build/bench/resolver/glibc build/bench/resolver/musl
strace -qq -c -e open,openat,read,close,socket,connect,sendto,recvfrom,mmap,munmap \
    build/bench/resolver/npklibc >/dev/null
```

## N32 — Static SQLite

**SQLite exposed three costs in the byte loops.** The most visible was an equal-prefix `memcmp` in an update followed by rollback. With 8,193-byte BLOBs, CPU time on logical CPU 0 fell from 11.47 to 4.07 µs per row after the [copy, fill and comparison changes](../src/bytes.npk). glibc took 3.42 µs and musl took 6.76 µs. Indexed lookups are close to glibc on this host. Inserts and sorts need more work.

### Method

The [runner](sqlite_bench.py) linked the same GCC 15.2 C caller and SQLite 3.50.4 engine objects against the [first working archive](https://github.com/shaglama/npklibc/commit/8005764bcf07da12834ebefcbfaa22b4913f51ff) (`base`) and the revised npklibc. It built the two references with their own headers and startup. All use static links, C17, `-O2 -fno-builtin`, the same [engine options](../tests/sqlite_checks.py), thread safety enabled and extension loading omitted. npklibc also uses freestanding compilation and local headers. Nitpick `2ab8d2c4`, LLVM 20.1.8, glibc 2.43, musl 1.2.5, Linux 7.0.0-56-generic, Intel Xeon Gold 6146 guest on 2026-12-31. The two logical CPUs share one busy VM. These are local observations.

One warm-up and seven timed runs per library, rotating the starting library after each round. The [timer](timer.h) uses Linux thread CPU time. The [workload](sqlite_bench.c) opens a fresh in-memory database per payload size, with 4,096-byte pages and temporary storage in memory. These timings exclude disk durability and contention, both covered separately by the [correctness tests](../docs/testing.md#static-sqlite).

- Insert 4,096 rows in one transaction with a unique secondary index. Bind transient binary data on every iteration.
- Probe the secondary index 16,384 times in permuted order. Check the byte count and both ends of each result.
- Run eight sorts of all 4,096 keys. Check row order and SQLite's sort counter.
- Update all rows and roll back the transaction. Check the affected count and every restored amount.

### SQLite results

Medians in ns per row, or per lookup. The full samples include all five payload sizes and every trial on [CPU 0](2026-12-31-sqlite.csv) and [CPU 3](2026-12-31-sqlite-cpu3.csv).

| Workload | Bytes | Base | npklibc | glibc | musl |
| --- | ---: | ---: | ---: | ---: | ---: |
| Insert | 64 | 1,332 | 1,115 | 877 | 1,816 |
| Insert | 2,047 | 9,982 | 6,158 | 5,314 | 19,156 |
| Insert | 2,048 | 10,848 | 7,021 | 3,262 | 19,479 |
| Insert | 2,049 | 10,695 | 6,933 | 3,303 | 19,594 |
| Insert | 8,193 | 20,145 | 11,746 | 8,610 | 30,835 |
| Lookup | 2,048 | 2,492 | 2,273 | 2,118 | 2,721 |
| Lookup | 8,193 | 4,982 | 4,168 | 3,884 | 5,321 |
| Sort | 2,048 | 301 | 281 | 220 | 362 |
| Update and rollback | 2,048 | 10,769 | 10,359 | 8,841 | 11,680 |
| Update and rollback | 8,193 | 11,470 | 4,069 | 3,419 | 6,764 |

The table uses CPU 0. For npklibc the seven 2,048-byte insert runs ranged from 6,785 to 8,472 ns, the lookups from 2,199 to 2,602 ns and the 8,193-byte rollback from 3,981 to 4,152 ns.

On CPU 3 the same three medians were 7,123 ns (6,923–8,547), 2,229 ns (2,136–2,336) and 4,451 ns (4,089–5,164). Both CPUs showed a 35–37% reduction in 2,048-byte insert time and about 64% for the 8,193-byte update and rollback. npklibc used less CPU than musl in all 20 cases on both CPUs. glibc led all 20. Four lookups met the 10% target on CPU 0 and one did on CPU 3. Treat the small differences between sort builds as unresolved.

### What changed in the byte loops

- With the pinned compiler, `for (int64:i in 0i64...n)` in `memset` kept a scalar byte store. Switching to a checked `while` with `decreases n - i` also left a scalar loop. A decreasing measure of `SLICE_LIMIT - i` gave LLVM a constant upper bound. It emitted two 16-byte stores per full vector iteration. The actual loop guard remains `i < n` and the destination is still a checked slice of length `n`.
- For `memcpy`, the same change widened the main loop from one eight-byte transfer to two 16-byte transfers. Setting up the vector loop cost more on small buffers. The [short path](../src/bytes.npk) retains the original range loop through 64 bytes. The dispatch still costs around one nanosecond at eight bytes on both CPUs.
- `memcmp` compares eight bytes at a time for equality. Building a word out of eight separately indexed bytes in a fixed-length checked slice lets LLVM emit a single unaligned load without assuming a word-aligned address. Constructing that word in a helper taking a variable-length slice and an index left function calls and was slower than the original in a first trial. The revised loop skips only complete equal groups and resolves the first unequal group or tail byte by byte. [Opposing mismatches](../tests/compare.c) check unsigned order, and [guard pages](../tests/guards.c) catch any access past the end.

[Hot-buffer controls](bulk.c) on [CPU 0](2026-12-31-sqlite-bytes.csv) and [CPU 3](2026-12-31-sqlite-bytes-cpu3.csv) use the same clock, rotation and archives. Each sample makes `4000000 / (n+8) + 500` calls, with integer division, a memory barrier per call and an observed result. The suffix is the destination offset in bytes. Equal, first and last refer to the position of a mismatch in `memcmp`, with equal indicating none. The zero-length controls all compare empty ranges.

| Operation at offset 0 | Bytes | Base ns | npklibc ns | glibc ns | musl ns |
| --- | ---: | ---: | ---: | ---: | ---: |
| Copy | 8 | 2.4 | 3.4 | 2.1 | 8.5 |
| Copy | 64 | 5.1 | 5.6 | 1.6 | 8.3 |
| Copy | 2,048 | 76.5 | 50.1 | 21.4 | 26.3 |
| Fill | 2,048 | 1,629.8 | 50.0 | 17.1 | 20.5 |
| Compare equal | 2,048 | 2,065.0 | 95.4 | 19.3 | 676.9 |
| Compare first differs | 2,048 | 3.2 | 3.4 | 2.4 | 2.3 |
| Compare last differs | 2,048 | 2,061.5 | 101.8 | 20.7 | 685.9 |

The table uses CPU 0. The early mismatch cost rose 6% on CPU 0 and 8% on CPU 3. A group mismatch now needs a byte check as well. Keep first and last differences in future comparisons. Revisit the cutoff, constant decreasing measure and explicit eight-byte grouping on the next compiler pin. Prefer the simple loops when they pass the same cases, remove the short-input penalty and retain comparable bulk and application costs.

### Remaining costs

A separate diagnostic link used `ld.lld -r --wrap` on the engine object to count its calls into libc. In the 8,193-byte rollback there were 12,285 calls to `memcmp` covering 33,586,942 bytes. On CPU 4, timestamps around the calls accounted for about 59% of the instrumented phase with the [previous comparison loop](https://github.com/shaglama/npklibc/commit/748af9e1fd5efb69b09a673a8650dc804f191bfb) and 9% with the new one. These are approximate shares including instrumentation and scheduling noise. The timed builds above have no wrappers.

Inserting 2,048-byte values still costs over twice as much as glibc. The trace counted 12,623 `malloc` requests for 38,159,744 bytes and 26,488 `memmove` calls covering 10,134,278 bytes. Both warrant a closer look. Disabling SQLite mutexes in a separate single-threaded process left a large gap on [CPU 0](2026-12-31-sqlite-single.csv) and [CPU 3](2026-12-31-sqlite-single-cpu3.csv). For instance CPU 0 took 6,533 ns per insert with npklibc and 2,789 ns with glibc. The normal integration and concurrency tests always enable mutexes.

| Static benchmark | Text bytes | Peak RSS in KiB | mmap | munmap | brk |
| --- | ---: | ---: | ---: | ---: | ---: |
| Base | 1,567,518 | 41,132 | 577 | 575 | 0 |
| npklibc | 1,569,926 | 41,212 | 577 | 575 | 0 |
| glibc | 2,578,992 | 41,836 | 1 | 1 | 708 |
| musl | 1,383,762 | 43,772 | 21,034 | 21,031 | 10 |

GNU `size`, one child per `getrusage(RUSAGE_CHILDREN)` measurement and a separate `strace -c` run cover all five sizes in one process. Allocation policies differ. The syscall counts alone cannot explain time spent in the allocator.

**String builder comparison point.** The [standalone runtime probe](concat.npk) measured a median 3,273 ns, 3,176 ns and 20,932 ns per append for 2,047, 2,048 and 2,049 output bytes. The [seven samples](2026-12-31-sqlite-concat.csv) are noisy monotonic elapsed times. The last step still shows the [N01](#n01--the-string-construction-boundary) cliff at **6.59×**. SQLite binds existing binary buffers. Its numbers do not measure Nitpick string construction.

### Reproduction

Save the first working revision's `build/O2/libc.a` and `crt1.o` under `build/sqlite-base/` for the optional `--base` control. From the revised checkout run `scripts/build.sh -O2` and `scripts/reference.sh`. Put LLVM 20 on PATH. Run once on each available CPU and save the CSVs between runs. Use `--reuse-engine` only when the O2 GCC objects already match the source, options and headers.

```sh
taskset -c 0 python3 research/sqlite_bench.py --base build/sqlite-base
taskset -c 0 python3 research/sqlite_bench.py --reuse-engine --single-thread --base build/sqlite-base
taskset -c 0 python3 research/sqlite_bench.py --bytes --base build/sqlite-base
size build/bench/sqlite/{base,npklibc,glibc,musl}
strace -qq -c -e mmap,munmap,mremap,brk,futex build/bench/sqlite/npklibc >/dev/null
objdump -d -Mintel --disassemble=memcmp build/bench/sqlite/npklibc
```

The normal and mutex-disabled samples are in `build/bench/sqlite/{samples,single}.csv`. The byte controls are in `build/bench/bulk/samples.csv`. Run `scripts/bench.sh` for a fresh engine build, default SQLite and byte measurements and the independent string probe.

## N33 — Static PIE

The first working [relocator](https://github.com/shaglama/npklibc/commit/ba2f09e5c01df0966eb6970db83f116758b4fbde) walked the program headers once per pointer in both validation and application. A tiny program barely noticed. A dense pointer table made the repeated search the main cost.

### What changed

[The current implementation](../src/relocate.npk) remembers the first and last legal eight-byte start offsets in one writable segment. It clips those bounds around the dynamic table. A pointer starting four bytes before that table still fails validation. RELA reads immutable records, so the application pass can use the checked offsets directly. A full RELR bitmap inside that window checks one contiguous interval, then checks the additions for all 63 fields. Sparse and unaligned records still use the general path.

Two other experiments changed startup.

- LLD rewrote the checked `drain` prologue to force a call to `__morestack` when the new assembly finalizer lacked the GNU split-stack compatibility notes. The program wrote its main marker, then exited 125 before any registered handler. The entry object now carries the same notes as the syscall and thread assembly. Inspect `objdump -d --disassemble=drain build/O2/wide-pie-gcc-ld.lld` and run the [lifecycle fixture](../tests/pie.c).
- GNU ld 2.46 split a RELRO interval around a page hole with 8 KiB-aligned TLS. Requiring one containing load rejected the image with status 126. A syscall trace of the revised fixture shows one 12 KiB read-only range and another 4 KiB range, skipping one page. The [entry tests](../tests/pie_checks.py) check both threads and protected data with ordinary and over-aligned TLS.

### Measurement

[The runner](pie.py) builds one GCC 15.2 caller at O2 with `-fPIE` and links that object in all five npklibc configurations. The baseline uses the first working PIE archive with the current entry object. Every other archive member compared byte for byte. The two native libraries use their own startup objects and default static PIE encodings. Each [process](pie.c) dereferences an initialized TLS pointer in a constructor, checks the result and visits every extra pointer before normal exit. The zero row still includes runtime and constructor fixups.

Each cell is the median of seven batches of 31 fresh processes after one warm-up batch. The order rotates each round. Each batch records median child user plus system CPU time from `wait4` and median wall time from just before spawn through wait. This covers the entire process, including kernel setup, page faults, validation, the pointer loop and shutdown. Subtracting two short medians cannot isolate relocation time.

Linux 7.0.0-56-generic, Intel Xeon Gold 6146, LLVM and LLD 20.1.8, GNU ld 2.46, glibc 2.43, musl 1.2.5-3build1 and [Nitpick 2ab8d2c4](../.github/ci/pins.env). Logical CPUs 0 and 3 belong to one machine. These are local measurements with no CI timing threshold.

### Results

Median child CPU time in microseconds per process. The [CPU 0 samples](2026-12-31-pie-cpu0.csv) and [CPU 3 samples](2026-12-31-pie-cpu3.csv) include file sizes and all seven batch medians for each configuration.

| Library and link | CPU 0, no extra slots | 4,096 | 65,536 | CPU 3, no extra slots | 4,096 | 65,536 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| npklibc fixed | 173 | 213 | 280 | 184 | 205 | 287 |
| npklibc RELA, first | 176 | 398 | 3,379 | 187 | 382 | 3,355 |
| npklibc RELA, revised | 172 | 261 | 987 | 181 | 253 | 1,030 |
| npklibc packed, first | 181 | 415 | 3,510 | 190 | 407 | 3,530 |
| npklibc packed, revised | 183 | 264 | 1,052 | 192 | 244 | 1,088 |
| musl fixed | 128 | 154 | 195 | 136 | 149 | 198 |
| musl PIE | 139 | 218 | 737 | 144 | 198 | 670 |
| glibc fixed | 354 | 397 | 440 | 374 | 384 | 430 |
| glibc PIE | 348 | 427 | 1,130 | 366 | 414 | 1,009 |

For 65,536 pointers, both encodings cut total process CPU time by about 70% against their first versions. For RELA on CPU 0 the seven medians ranged from 953 to 1,450 µs, compared with 942–1,378 for glibc and 671–945 for musl. CPU 3 gave 967–1,114, 942–1,102 and 638–744 respectively. The overlap with glibc and the change in rank give no consistent winner there. The revised RELA medians were still 34% and 54% above musl. The 4,096-slot case also missed the 10% target. In the smallest case the change against the first version was within 4% on both CPUs.

**Size and system calls.** Packing reduced the 65,536-pointer npklibc executable from 2,133,472 to 568,704 bytes. The dynamic table reported 1,573,128 bytes of RELA records or 8,392 bytes of RELR records. Packed startup cost about 6% more CPU in that case. The comparable native PIE files were 2,120,008 bytes for musl and 2,955,312 for glibc. Separate traces counted 9 calls for fixed npklibc and 10 for either PIE encoding including `execve` and `exit_group`. The extra call protected RELRO. musl PIE made 4 calls and glibc PIE made 15. The libraries have different guard, protection and initialization policies. Revisit the two passes over implicit addends and the cost of fresh guarded mappings separately.

**Independent Nitpick control.** The [string probe](concat.npk) concatenates a prebuilt prefix with one byte 10,000 times using the pinned standalone runtime. [Seven samples](2026-12-31-pie-concat.csv) gave 1,841, 1,843 and 11,195 ns per concatenation at result lengths 2,047, 2,048 and 2,049. The jump is still present. The relocator uses integer offsets and caller-supplied tables and builds no strings.

### Reproduce

Run `scripts/build.sh -O2` and `scripts/reference.sh`, then put LLVM 20 on PATH. The optional `--base` comparison needs the first archive built at `ba2f09e` and the current `rcrt1.o` together in `build/pie-base/`. Omit that argument to measure just the current build and the two native libraries. Save the output CSV after each run.

```sh
for cpu in 0 3; do
    taskset -c "$cpu" python3 research/pie.py --base build/pie-base
    cp build/bench/pie/samples.csv "build/bench/pie/cpu$cpu.csv"
done
readelf -dW build/bench/pie/npklibc-packed-65536
strace -qq -c build/bench/pie/npklibc-rela-65536
```

The default `scripts/bench.sh` run includes the standalone string probe and the current startup measurements.

## N34 — Shared startup

The [first interpreter](https://github.com/shaglama/npklibc/commit/ae6b75ba383cf581fb4a0b036e361eaf4c1164ac) read each candidate symbol name in load order for each import. The [bounded lookup](../src/ld_bind.npk) computes the SysV and GNU hashes together in a wider integer with arithmetic checks enabled. It follows the appropriate bucket and chain in each image. A one-symbol launch costs about the same. At 1,024 distinct data imports this reduced median child CPU time by a factor of 12.8 on CPU 0 and 13.1 on CPU 3.

### What the measurements cover

[The runner](loader.py) builds one PIC caller and one GNU-hashed library per size. Each pointer requires a data relocation to a different external symbol. The program reads through every pointer and checks the integer value. Each libc gets its own entry files, interpreter and eager link. The timed [fresh process](startup.py) includes setup, binding, the verification loop and exit. It excludes parent CPU time. After a warm-up, rotate the order of the variants and take the median of seven batches of 31 launches. Each batch reports median child user plus system CPU and elapsed time separately.

Measured December 31, 2026 (local time), Linux 7.0.0-56-generic on an Intel Xeon Gold 6146. Logical CPUs 0 and 3 share one host. GCC 15.2.0, LLVM and LLD 20.1.8, [pinned Nitpick](../.github/ci/pins.env) at `2ab8d2c4`, musl 1.2.5-3build1 and glibc 2.43. Numbers below are microseconds of CPU per process. The [CPU 0](2026-12-31-loader-cpu0.csv) and [CPU 3](2026-12-31-loader-cpu3.csv) samples use the final build. The [two earlier runs](2026-12-31-loader-pilots.csv) include a noisy one-symbol batch on CPU 0 and predate the final ELF version check.

| CPU | Imports | First interpreter | Hash lookup | musl | glibc |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 1 | 422 | 423 | 387 | 756 |
| 0 | 128 | 473 | 388 | 346 | 702 |
| 0 | 1,024 | 7,141 | 556 | 466 | 895 |
| 3 | 1 | 412 | 412 | 374 | 750 |
| 3 | 128 | 518 | 420 | 381 | 758 |
| 3 | 1,024 | 6,926 | 527 | 435 | 802 |

At 1,024 imports, the seven medians spanned 542–571 µs on CPU 0 and 522–537 µs on CPU 3. This was 34–38% less CPU than glibc and 19–21% more than musl. That gap exceeds the [10% tuning target](../docs/testing.md#performance-method). At one import the gap to musl was about 10%. Absolute costs varied between runs on this shared machine. Compare within each row and repeat on another machine before generalizing.

A separate syscall trace counted 35 calls for npklibc and 18 for musl at 1,024 imports. The former maps a separate libc, reserves image ranges and switches stacks. The latter uses its interpreter as libc. The npklibc interpreter is 18,504 bytes and the library is 728,792 bytes on disk. Try a GNU bloom filter for frequent misses and measure mapping costs separately before changing the startup layout.

### Compatibility findings

- The previous local-exec TLS references in five libc scratch buffers prevented a shared link. Initial-exec references work for these permanent modules and still link in both static modes. Revisit the model for modules loaded after worker creation.
- GNU ld 2.46 produced an import-only DSO with two dynamic symbols and no nonempty GNU hash bucket. Its first hashed index was one. LLD and npkld used two. The [reader](../src/ld_dynamic.npk) bounds additional imports by the following string table in this layout. The [graph test](../tests/loader_checks.py) reproduces it.
- Musl reused the `inet_ntoa` result buffer across threads. The [comparison](../tests/loader/main.c) checks the returned address text immediately on all three libraries and retained per-thread text only on npklibc.

**Independent string control.** [Seven samples](2026-12-31-loader-concat.csv) of the standalone [concat probe](concat.npk) gave median elapsed times of 2,484, 2,116 and 13,716 ns for 2,047, 2,048 and 2,049 output bytes. The last step was 6.5×. The [N01 boundary](#n01--the-string-construction-boundary) is still visible. The loader builds paths in a bounded byte buffer. Repeat the control when the compiler or builder changes.

### Reproduce shared startup

Run `scripts/bench.sh` for the current variants. For the comparison below, build commit `ae6b75b` with `scripts/build.sh -O2` in a separate export and put its `dcrt1.o`, `ld-npk.so.1` and `libnpkc.so.1` in `build/loader-base`. Keep the project LLVM tools on PATH.

```sh
for cpu in 0 3; do
    taskset -c "$cpu" python3 research/loader.py --base build/loader-base
    cp build/bench/loader/samples.csv "build/bench/loader/cpu$cpu.csv"
done
readelf -rW build/bench/loader/npklibc-1024 | grep -c R_X86_64_64
strace -qq -c build/bench/loader/npklibc-1024
strace -qq -c build/bench/loader/musl-1024
```

## N35 — Shared binding

### Branching on a field of a large struct

At the [first working revision](https://github.com/shaglama/npklibc/commit/448d8547d6719da86c36c238f88ba3966cc9e6be), a branch on `g.reason` loaded the entire dependency graph in the unoptimized LLVM IR before extracting the field. The graph included a 64-object array. The diagnostic function alone occupied 300,803 bytes of machine code at O0. Moving those arrays behind a pointer to the same scratch allocation reduced the function to 765 bytes. No extra system call is needed.

The [reproducer](field.npk) puts a 512-word array next to a count. Returning the count directly did not reproduce the difference. Branching on it did. With the [pinned compiler](../.github/ci/pins.env) at `2ab8d2c4` and LLVM 20.1.8, `p.count` generated a struct load and `extractvalue`. Reading through the field address, `<-(@p.count)`, generated a scalar load. The [bench script](../scripts/bench.sh) prints both symbol sizes with `nm -S`.

| Bytes | Before | After |
| --- | ---: | ---: |
| Reproducer at O0, direct vs address | 3,626 | 69 |
| Reproducer at O2, direct vs address | 17 | 17 |
| O0 `npk.tls.c_tls_get_addr` in the PIC object | 5,776 | 726 |
| O0 `ld-npk.so.1` file | 1,259,144 | 147,688 |
| O2 `ld-npk.so.1` file | 24,456 | 24,440 |

The file sizes include other changes between those revisions. The isolated reproducer measures just the field expression. Revisit the explicit address reads in the [TLS code](../src/tls.npk) and [callback cursor](../src/lifecycle.npk) when direct conditional reads lower to a scalar load at O0. Check the object sizes at both levels and rerun the binding matrix before removing them.

### Shared TLS access costs

[One PIC caller](binding.c) calls a DSO through the PLT, increments a volatile thread-local counter and sums the results. The [driver](binding.py) reuses the same caller object and one identical DSO per model for all three runtimes. It checks the relocation with `readelf`, warms the function once, times 2,000,000 calls with the thread CPU clock and verifies the sum. Discard one warm-up process per variant, rotate order and report the median of seven processes. These numbers include the call, increment and sum. Process startup and the first access fall outside the timed interval.

Measured December 31, 2026 local time on the same Xeon Gold 6146 guest as [N34](#n34--shared-startup), Linux 7.0.0-56-generic, GCC 15.2.0 at O2, LLD 20.1.8, glibc 2.43 and musl 1.2.5-3build1. [CPU 0](2026-12-31-binding-cpu0.csv) and [CPU 3](2026-12-31-binding-cpu3.csv) share the host. Units are nanoseconds per call.

| CPU | Access model | npklibc | musl | glibc |
| ---: | --- | ---: | ---: | ---: |
| 0 | Initial-exec | 1.883 | 1.631 | 1.606 |
| 0 | General-dynamic | 4.694 | 3.227 | 3.495 |
| 0 | TLSDESC | 3.205 | 3.160 | 2.699 |
| 3 | Initial-exec | 1.931 | 1.658 | 1.718 |
| 3 | General-dynamic | 4.730 | 3.432 | 3.805 |
| 3 | TLSDESC | 3.568 | 3.501 | 3.220 |

TLSDESC was within 0.07 ns of musl in both runs. General-dynamic took 0.93–1.47 ns longer than the references. Disassembly shows one call to `__tls_get_addr` per increment. The npklibc path checks the stack, module ID, byte offset and address arithmetic. Even initial-exec, which skips that resolver entirely, shows some variation across the three executables. These timings cannot isolate the cost of any individual check.

A [separate experiment](2026-12-31-binding-checks.csv) changed the pair to unsigned words, tested the shared case first and checked upper bounds before casting back to signed offsets. Two warm-ups and 21 alternating trials per CPU used the same dynamic executable with just the libc selected by `LD_LIBRARY_PATH`. Median times rose from 4.610 to 5.278 ns on CPU 0 and from 4.563 to 5.237 ns on CPU 3. Keep the signed checks. When runtime loading introduces per-thread module pointers, compare the extra memory and thread creation costs alongside these hot calls.

### Linker and optimizer observations

On GNU ld the provider gave `COST_1` index 2 and `COST_2` index 3, while the client assigned them in reverse. LLD used matching indices in this fixture and emitted no parent auxiliary entry for `COST_2`. The [version tests](../tests/binding_checks.py) therefore require the results by name. Clang and npkcee could fold calls to definitions visible in the same translation unit at O2. Clang also optimized a direct check of the missing weak TLS address. Keep the interposable calls in separate translation units, store the weak address in a volatile pointer and inspect the resulting relocations.

After `scripts/test.sh`, run `python3 research/versions.py` with LLVM 20 on PATH. [This comparison](versions.py) links the [same observer](versions.c) against the existing GCC libraries. The provider exports 31 as `price@COST_1` and 42 as `price@@COST_2`. The client explicitly needs the old symbol and links against the default for its second call. A separate DSO has a plain unresolved `price` with no version requirement.

| Runtime | Explicit old | Linked default | Plain |
| --- | ---: | ---: | ---: |
| glibc 2.43 | 31 | 42 | 31 |
| musl 1.2.5 | 42 | 42 | 42 |
| npklibc | 31 | 42 | 42 |

GNU ld and LLD produced the same results. Exporting `price` from the executable changed all three calls to 9 on every runtime. For rebuilt callers we honor explicit requests and select the default for a plain import. Keep [that policy](../docs/abi.md#shared-binding-and-lifecycle) explicit in the tests because neither reference matches both choices.

**String control.** The standalone [concat probe](concat.npk) still shows the [N01 boundary](#n01--the-string-construction-boundary). [Seven samples per size](2026-12-31-binding-concat.csv) gave medians of 1,817, 1,647 and 11,266 ns at 2,047, 2,048 and 2,049 bytes, a 6.84× jump on the final byte. The loader compares names in place.

### Reproduce shared binding

After `scripts/bench.sh`, keep LLVM 20 on PATH. Choose logical CPUs available to this process.

```sh
nm -S build/bench/field-O{0,2}.o | grep npk.field
for cpu in 0 3; do
    taskset -c "$cpu" python3 research/binding.py
    cp build/bench/binding/samples.csv "build/bench/binding/cpu$cpu.csv"
done
objdump -d --disassemble=advance build/bench/binding/dynamic.so
objdump -d --disassemble=__tls_get_addr build/O2/libnpkc.so.1
```

## N36 — Runtime modules

### What the compiler did with noinline

[The small case](boundary.npk) calls a function marked `noinline` on the negative branch. The [pinned Nitpick compiler](../.github/ci/pins.env) at `2ab8d2c4` accepts the source but emits the definition without that LLVM attribute. LLVM 20.1.8 at O2 leaves zero calls to `slow`. With `--force-attribute=npk.boundary.slow:noinline` it leaves one. The [benchmark script](../scripts/bench.sh) prints both counts. Repeat this on each pin change.

This matters for [TLS](../src/tls.npk). The first access may need a mapping and a template copy. A cached access checks a generation and returns an offset within an existing block. Keeping the allocator separate made it possible to inline both lookup helpers into `__tls_get_addr`. The [build](../scripts/build.sh) applies three LLVM attributes to the O2 pthreads unit only. All runtime checks stay enabled. The same change set lets `dlsym` skip the callback cursor and avoids walking the dependency graph for a leaf handle.

[Paired runs](2026-12-31-modules-paired.csv) compare the [first working loader](https://github.com/shaglama/npklibc/commit/ce078546dcb2e245834431c7c508b1a1840f598a) (`base`) with the [tuned build](https://github.com/shaglama/npklibc/commit/ef29bc758fe3ed4896284d3eb2d7560b5b59ed42) (`trial`). Select the libc directory with `LD_LIBRARY_PATH` for the same [module client](modules.c) and [startup general-dynamic client](binding.c). Alternate the two builds, discard two warm-up pairs and take the median of 14 pairs on each CPU. Times are ns per operation.

| Operation | CPU 0 base | CPU 0 trial | CPU 3 base | CPU 3 trial |
| --- | ---: | ---: | ---: | ---: |
| Lookup | 82.25 | 74.44 | 81.90 | 75.75 |
| Cached plugin TLS call | 8.00 | 4.65 | 7.87 | 4.63 |
| Startup TLS call | 6.29 | 4.66 | 6.26 | 4.60 |
| Resident reopen and close | 106.38 | 105.98 | 105.60 | 106.34 |
| Fresh load through final close | 50,942 | 51,899 | 50,416 | 50,476 |

Plugin TLS time fell about 41% and startup TLS returned to the range in [N35](#n35--shared-binding). Reopen and reload showed no consistent improvement. The O2 shared library's `size` text column grew by 856 bytes. An [earlier isolated trial](2026-12-31-modules-hot.csv) compared outlining the installer alone (`outline`) with also inlining both helpers (`hot`). Cached plugin calls took 5.49 and 4.04 ns on CPU 0, 5.48 and 4.04 ns on CPU 3. Use the clean builds above for the overall comparison. When the compiler emits the attribute, remove the override and rerun the isolated probe and both TLS clients before deciding whether the other hints still help.

### Comparisons with the system loaders

On December 31, 2026 local time, the same Xeon Gold 6146 guest as [N35](#n35--shared-binding) ran Linux 7.0.0-56-generic, glibc 2.43 and musl 1.2.5-3build1. [The driver](modules.py) uses one GCC 15.2 O2 PIC caller object and one LLD 20.1.8 plugin across all three runtimes with builtins disabled. It rotates the order, drops the first round and takes the median of seven processes. Each reports thread CPU time. Raw trials on [CPU 0](2026-12-31-modules-cpu0.csv) and [CPU 3](2026-12-31-modules-cpu3.csv) include outliers. Both CPUs share the guest. These are local measurements with other work running.

| Operation | CPU | npklibc | musl | glibc |
| --- | ---: | ---: | ---: | ---: |
| `dlsym` hit, ns | 0 | 73.79 | 35.04 | 66.91 |
| | 3 | 75.15 | 34.61 | 68.31 |
| Reopen and close, ns | 0 | 105.71 | 82.00 | 108.20 |
| | 3 | 105.66 | 81.64 | 106.49 |
| Cached TLS call, ns | 0 | 4.48 | 2.93 | 3.42 |
| | 3 | 4.59 | 2.94 | 3.47 |
| Full reload, µs | 0 | 47.92 | — | 46.21 |
| | 3 | 48.42 | — | 45.18 |

Lookup checks 100,000 results against the first address. Reopen checks 100,000 handle pairs with an original reference held. The cached path calls through a function pointer two million times, increments a volatile thread-local value and checks the sum. Full reload opens a library, finds a data symbol, changes 41 to 42 and closes it 500 times. Each load must start at 41. The musl run keeps the module resident, so it has no equivalent reload number.

On these inputs reopening was within 3% of glibc and full reload took 4–7% longer. Both references still lead on symbol lookup and cached TLS. A useful next experiment is to separate locking and handle validation from name hashing, then vary the number of open objects and recheck unload and error isolation.

**String control.** [Seven samples per size](2026-12-31-modules-concat.csv) gave median times of 1,583, 1,566 and 9,833 ns at 2,047, 2,048 and 2,049 bytes. The [N01 boundary](#n01--the-string-construction-boundary) still costs 6.28× at the last step. The loader writes paths and errors directly into bounded buffers. Rerun the same control when the Nitpick string builder is available.

### Reproduce runtime module timings

After `scripts/bench.sh` with LLVM 20 on PATH, select two CPUs available to the process.

```sh
grep 'define.*npk.boundary.slow' build/bench/boundary.ll
for variant in regular forced; do
    awk '/call.*npk.boundary.slow/ {n++} END {print n+0}' "build/bench/boundary-$variant.ll"
done
for cpu in 0 3; do
    taskset -c "$cpu" python3 research/modules.py
    cp build/bench/modules/samples.csv "build/bench/modules/cpu$cpu.csv"
done
readelf -rW build/bench/modules/sample.so
objdump -d --disassemble=__tls_get_addr build/O2/libnpkc.so.1
```

## N37 — Unix text

### Resolving conflicting regex answers

[The generated corpus](regex_corpus.py) pairs each expression with the complete set of strings up to length five that it accepts over the alphabet `a`, `b`. Concatenation can only increase length, so discarding longer strings at each construction step is exact. Repetition needs at most five nonempty factors. We handle the optional outer anchors when choosing candidate spans. The first start position with a match wins, then the longest match at that start.

On 258,048 expression and input pairs, npklibc with GCC and npkcee and glibc 2.43 with GCC agreed with every expected span. The pinned musl 1.2.5 build differed on 2,555 spans. A reduced example is `((a{2})?b?)?` on `a`. The optional group can consume zero or two a's, followed by an optional b. Only the empty string matches this input. The musl build reported [0, 1), while glibc and both npklibc callers returned [0, 0).

After running `python3 research/regex_corpus.py --suite`, the second pair of characters in each row gives the start and end for `a`.

```sh
for lib in glibc-gcc musl-gcc npklibc-gcc npklibc-npkcee; do
    printf '%s ' "$lib"
    printf '%s\n' '((a{2})?b?)?' | "build/regex-corpus/$lib" | cut -c3-4
done
```

We keep the [independent comparison](../docs/testing.md#unix-text-and-accounts) separate from the shared byte transcript. This corpus checks overall matches. Ambiguous capture preferences and non-ASCII brackets still need separate work.

### Conversion and match costs

[The mapping check](codepages.c) feeds all 256 bytes in ASCII, ISO-8859-1, ISO-8859-2, ISO-8859-15, Windows-1252, Windows-1251 and KOI8-R through the UTF-32LE converter. All 1,792 mappings or invalid-byte results agreed with glibc. Each valid scalar also converted back to the starting byte.

The [probe](unix.c) converts 2,047, 2,048 and 2,049 ASCII bytes from UTF-8 to UTF-16LE with a reusable descriptor. The loop checks both counts and both pointers on each call. A separate pass checks every output byte. The regex case extracts two captures from `sample-2048` with a compiled `^([[:alpha:]]+)-([0-9]+)$` expression. Compilation and descriptor creation are outside the measured intervals.

The [first version](https://github.com/shaglama/npklibc/commit/4b0b36555f015112e68308afa74cfc98c8ac7362) decoded, dispatched and accounted for every ASCII scalar separately. [Conversion](../src/convert.npk) now widens each run in one loop, bounded by both buffers. Non-ASCII input and short output still pass through the scalar conversion checks. [Matching](../src/regex.npk) now avoids injecting later starting positions when every match must begin at offset zero relative to the search range. A top-level alternative or newline-sensitive anchor still allows later starts.

The [driver](unix.py) pins a process to one CPU, rotates library order, discards one warm-up and saves seven trials per library. The numbers below are median thread CPU nanoseconds per call under LLVM 20.1.8 and the pinned Nitpick compiler. Each trial times 1,000 conversions or 20,000 matches. The machine was busy with other builds. The [CPU 0](2026-12-31-unix-cpu0.csv) and [CPU 3](2026-12-31-unix-cpu3.csv) samples include the outliers. Both npklibc builds use the same anchored matcher, so that row is a control. The later build also extends word expansion, which the probe does not call.

| CPU | Operation | Before ASCII loop | npklibc | glibc 2.43 | musl 1.2.5 |
| --- | --- | ---: | ---: | ---: | ---: |
| 0 | UTF-16LE, 2,047 bytes in | 14,026 | 1,622 | 4,638 | 8,121 |
| 0 | UTF-16LE, 2,048 bytes in | 14,044 | 1,623 | 4,627 | 8,101 |
| 0 | UTF-16LE, 2,049 bytes in | 13,992 | 1,624 | 4,603 | 8,069 |
| 0 | regexec | 569 | 569 | 1,173 | 446 |
| 3 | UTF-16LE, 2,047 bytes in | 14,191 | 1,650 | 4,709 | 8,187 |
| 3 | UTF-16LE, 2,048 bytes in | 14,137 | 1,644 | 4,664 | 8,140 |
| 3 | UTF-16LE, 2,049 bytes in | 14,150 | 1,627 | 4,636 | 8,157 |
| 3 | regexec | 581 | 573 | 1,171 | 447 |

At 2,048 bytes the direct loop improved on the earlier conversion by about 8.6× on both CPUs. It also finished ahead of both native controls for these ASCII runs. The short capture search took about 28% longer than musl and about half the time of glibc. Measure mixed scripts, short conversions, failed searches and capture workspace allocation before extending either conclusion to other workloads.

**String control.** The [standalone concatenation samples](2026-12-31-unix-concat.csv) had medians of 3,843, 3,011 and 26,920 ns at 2,047, 2,048 and 2,049 bytes. This probe uses elapsed time, which varied substantially under load. An isolated repeat of the same binary under lighter load measured 1,661, 1,711 and 10,060 ns, a 5.9× increase on the last step. Both batches used one warm-up and seven rounds of 10,000 appends at each size. The [N01 jump](#n01--the-string-construction-boundary) remains visible in both. Neither the conversion loop nor the geometrically growing [word buffer](../src/words.npk) uses repeated Nitpick string concatenation. Recheck this boundary with the string builder, including quoted fields and embedded zeros in counted conversions.

### Reproduce Unix text measurements

Run `scripts/bench.sh` for the current build. For the paired comparison, keep the same tools on PATH and use the earlier archive with the same compiled caller. Choose two CPUs allowed by the host.

```sh
base=$(mktemp -d "$PWD/build/unix-base.XXXXXX")
git archive 4b0b36555f015112e68308afa74cfc98c8ac7362 | tar -x -C "$base"
ln -s "$PWD/.tools" "$base/.tools"
(cd "$base" && scripts/build.sh -O2)
for cpu in 0 3; do
    NPK_UNIX_BASE="$base/build/O2" taskset -c "$cpu" python3 research/unix.py
    cp build/bench/unix/samples.csv "build/bench/unix/cpu$cpu.csv"
done
sed -n '1p;/^concat,/p' build/bench/samples.csv
```

## N38 — POSIX IPC

[Raw samples](2027-01-01-ipc.csv) from January 1, 2027 on the Xeon Gold 6146 guest, Linux 7.0.0-56-generic, GCC 15.2.0, LLVM 20.1.8 and [Nitpick 2ab8d2c4](https://github.com/alternative-intelligence-cp/nitpick/commit/2ab8d2c4b258d516400371dc8211d513b915d3cf). The [runner](ipc.py) links the [same caller](ipc.c) statically at `-O2` with builtins disabled against npklibc, glibc 2.43 and musl 1.2.5-3build1. It pins the caller and its workers to one logical CPU, rotates the library order and discards the first round. Each entry is the median of seven samples in nanoseconds.

| CPU | Operation | npklibc | glibc | musl |
| --- | --- | ---: | ---: | ---: |
| 0 | Named semaphore wait and post | 17.70 | 17.30 | 18.19 |
| 3 | Named semaphore wait and post | 19.80 | 20.06 | 21.34 |
| 0 | Queue send and receive, 32 bytes | 1,825 | 1,824 | 1,806 |
| 3 | Queue send and receive, 32 bytes | 2,122 | 2,110 | 2,099 |
| 0 | AIO read and collect, 4 KiB | 11,903 | 13,291 | 60,836 |
| 3 | AIO read and collect, 4 KiB | 13,651 | 15,075 | 64,044 |

**IPC.** Each CPU-time sample covers 200,000 uncontended wait/post pairs or 10,000 queue round trips. Creation, unlinking and close are outside the timer. The receive checks both priority and payload. Semaphore times were within 3% of glibc on both CPUs and queue times within 2% of both controls. The uncontended semaphore stays in the shared mapping. Each queue round trip makes two kernel calls. Contended wakeups and interprocess scheduling costs need separate measurements.

**AIO.** Each elapsed-time sample covers 1,000 sequential reads from a resident file, including submission, suspension when needed and collection. The first submission includes worker startup. The npklibc median was about 10% lower than glibc on both CPUs. The ranges overlap. The current [implementation](../src/async_io.npk) reuses a worker for successive requests. This measures latency on one CPU with one outstanding operation. It says little about disk throughput, cross-CPU wakeups or deep queues.

**String control.** The [separate Nitpick runtime samples](2027-01-01-ipc-concat.csv) had medians of 1,862, 1,849 and 11,512 ns for 2,047, 2,048 and 2,049 bytes. The step across 2 KiB was 6.2× in this run. The [handoff example](../examples/handoff.c) passes a byte count and reuses a fixed page, so it has no concatenation step. Rerun the standalone control on the next compiler and string-builder update.

### Reproduce IPC measurements

Run `scripts/bench.sh` first. Choose two allowed CPUs and retain each output before running the next trial.

```sh
for cpu in 0 3; do
    taskset -c "$cpu" python3 research/ipc.py
    cp build/bench/ipc/samples.csv "build/bench/ipc/cpu$cpu.csv"
done
sed -n '1p;/^concat,/p' build/bench/samples.csv
```

## N39 — Shell utilities and compiler library attributes

[Raw samples](2027-01-01-shell.csv) and [pre-optimization baseline](2027-01-01-shell-before.csv) from January 1, 2027 on the Xeon Gold 6146 guest, Linux 7.0.0-56-generic, GCC 15.2.0, LLVM 20.1.8 and [Nitpick 2ab8d2c4](https://github.com/alternative-intelligence-cp/nitpick/commit/2ab8d2c4b258d516400371dc8211d513b915d3cf). The [runner](shell.py) compiles [shell.c](shell.c) statically at `-O2` with builtins disabled against npklibc, glibc 2.43 and musl 1.2.5-3build1, pins execution to one logical CPU, rotates library order and discards the first warm-up trial. Values are median thread CPU nanoseconds per call across seven trials.

| CPU | Operation | Before | npklibc | glibc | musl |
| --- | --- | ---: | ---: | ---: | ---: |
| 0 | `stpcpy`, 2,048 bytes | 1,244.5 | 626.2 | 30.2 | 213.4 |
| 3 | `stpcpy`, 2,048 bytes | 1,082.8 | 629.1 | 33.6 | 215.2 |
| 0 | `mempcpy`, 2,048 bytes | 55.1 | 55.4 | 22.9 | 36.7 |
| 3 | `mempcpy`, 2,048 bytes | 46.7 | 55.8 | 23.4 | 36.6 |
| 0 | `getopt_long`, 6 arguments | 229.5 | 201.7 | 105.9 | 90.1 |
| 3 | `getopt_long`, 6 arguments | 195.5 | 201.3 | 107.6 | 93.0 |
| 0 | `scandir` + `alphasort`, 64 files | 38,423 | 34,397 | 26,623 | 91,311 |
| 3 | `scandir` + `alphasort`, 64 files | 32,787 | 34,076 | 26,453 | 80,222 |

**Utilities and optimization.** The first `c_stpcpy` implementation copied one byte at a time. Rewriting `c_stpcpy` and `c_stpncpy` in [strings.npk](../src/strings.npk) to call `c_strlen`/`c_strnlen` followed by the checked slice `c_memcpy`/`c_memset` cut 2,048-byte `stpcpy` latency by 1.99× on CPU 0 and 1.72× on CPU 3. The remaining gap against glibc and musl is `c_strlen`'s scalar byte scan, which belongs to Package 805. Deferring the `POSIXLY_CORRECT` environment lookup in [match.npk](../src/match.npk) until a non-option argument is seen avoids repeated `environ` scans during option-only arguments; the remaining cost vs native libraries includes acquiring the shared environment gate on each `getopt_long` call. `scandir` with `alphasort` on a 64-file directory finished 2.4–2.7× faster than musl and within 29% of glibc.

**LLVM 20 `ctermid` `nocapture` fold and `npkcee -fno-builtin`.** Running `tests/posix_proc.c` under `npkcee -O2 -fno-builtin` uncovered a double compiler finding, reduced in [ctermid_fold.c](ctermid_fold.c):

- LLVM 20.1.8's `InferFunctionAttrs` marks `LibFunc_ctermid`'s pointer parameter `nocapture`, even though POSIX `ctermid(s)` returns `s` when `s != NULL`. At `-O2`, both `clang -O2` (without `-fno-builtin`) and `npkcee -O2 -fno-builtin` fold `ctermid(buf) == buf` unconditionally to `0`.
- Under `-fno-builtin`, `clang` attaches `"no-builtins"` to external declarations as well as defined functions, suppressing `InferFunctionAttrs` on `declare ptr @ctermid(ptr)`. `npkcee` currently attaches `"no-builtins"` only to defined functions, leaving external declarations exposed to libcall attribute inference.

Reproduce with `clang -std=c17 -O2 -S -emit-llvm research/ctermid_fold.c -o -` and `npkcee -std=c17 -O2 -fno-builtin -S -emit-llvm research/ctermid_fold.c -o -`. [tests/posix_proc.c](../tests/posix_proc.c) invokes `ctermid` through a volatile function pointer for the pointer-identity check while still testing the direct call.

**String control.** The [standalone Nitpick concatenation control](2027-01-01-shell-concat.csv) measured medians of 2,251.1, 2,158.0 and 12,545.8 ns at 2,047, 2,048 and 2,049 bytes (a 5.8× jump at 2,049 bytes). None of the new POSIX utilities or `examples/manifest.c` use repeated Nitpick string concatenation.

### Reproduce shell utility measurements

Run `scripts/bench.sh`, then pin `research/shell.py` to two allowed CPUs:

```sh
for cpu in 0 3; do
    taskset -c "$cpu" python3 research/shell.py
    cp build/bench/shell/samples.csv "build/bench/shell/cpu$cpu.csv"
done
sed -n '1p;/^concat,/p' build/bench/samples.csv
```

## N40 — Compiler predefined macros and header ownership

Package 801 audited all 96 headers in `include/` across GCC (13.3 on Ubuntu 24.04 CI, 15.2 locally), pinned Clang 20.1.8 and sister compiler `npkcee` using `-std=c17`, `-std=c23`, `-Wundef -Werror` and `-nostdinc -Iinclude`. No runtime code changed, so no benchmark shift applies. Three compiler-boundary observations directly govern Package 802 (`Close C17 gaps and reconcile compiler headers`):

1. **Predefined ISO C17 environment macros (`__STDC_ISO_10646__` and `<stdc-predef.h>`).** All three compilers agree on `__STDC__=1`, `__STDC_HOSTED__=1`, `__STDC_VERSION__=201710L` (`202311L` under `-std=c23` on Clang 20, `npkcee` and GCC 15; GCC 13.3 still uses `-std=c2x` with `202000L`), LP64/little-endian macros, all float precision macros (`__LDBL_MANT_DIG__=64`, `__FLT_EVAL_METHOD__=0`) and `__STDC_UTF_16__`/`__STDC_UTF_32__=1`. They diverge on `__STDC_ISO_10646__`: `npkcee` predefines `201706L`, Clang leaves it undefined, and GCC relies on automatically pre-including `<stdc-predef.h>` (which `-nostdinc` skips unless `include/stdc-predef.h` is provided). Package 802 should decide whether `include/stdc-predef.h` ships and record the Annex F / optional macro disposition uniformly across all three compilers.
2. **Clang pre-declared `_setjmp` builtin.** Without `-fno-builtin`, Clang 20 pre-declares `_setjmp` as a compiler builtin function even in strict `-std=c17` when `<setjmp.h>` hides `_setjmp`, causing a conflicting `extern int _setjmp;` isolation probe to fail. Passing `-fno-builtin` (matching `tests/cc.py:LOCAL`) suppresses Clang's pre-declaration and aligns all three compilers on negative namespace tests.
3. **14 shared compiler headers.** [roadmap/inventory.md](../roadmap/inventory.md#compiler-header-ownership-reconciliation-packages-802-803) inventories the 14 headers that exist in both npklibc's scope and compiler resource trees (`../npkcee/include/npkcee/`, GCC, Clang): `complex.h`, `float.h`, `iso646.h`, `limits.h`, `stdalign.h`, `stdarg.h`, `stdatomic.h`, `stdbool.h`, `stdbit.h`, `stdckdint.h`, `stddef.h`, `stdint.h`, `stdnoreturn.h` and `tgmath.h`. Under `-nostdinc -Iinclude`, npklibc owns all of them today; Package 802 will add the remaining two C17 headers (`iso646.h`, `stdalign.h`) and `L_tmpnam`/`tmpnam` in `<stdio.h>` while reconciling compiler-vs-library ownership.

## N41 — C17 conformance audit and compiler-header reconciliation

Package 802 closed the remaining 17 C17 declarations (`iso646.h`, `stdalign.h`, `L_tmpnam`/`tmpnam`), added `include/stdc-predef.h` and audited all 29 C17 headers and Annex F/G runtime behavior across GCC 15.2 (13.3 in CI), pinned Clang 20.1.8 and sister compiler `npkcee` against glibc and musl. No hot-path string, allocator or I/O loops changed (only `fmin*`/`fmax*` exception safety, `aligned_alloc` size validation and new `tmpnam`).

1. **SSE2 `cmpltsd`/`cmpltss` quiet-NaN `FE_INVALID` bug in `fmin`/`fmax`.** [scripts/math_abi.py](../scripts/math_abi.py) previously emitted branchless `fcmp olt`/`fcmp ogt` + `select` without `strictfp`. LLVM 20 lowered those comparisons to SSE2 `cmpltsd` / `cmpltss` (predicate `0x01`, ordered signaling), which sets `MXCSR.IE` (`FE_INVALID`) on quiet NaN operands in violation of C17 Annex F.10.9.2–F.10.9.3 (`fminl`/`fmaxl` used x87 `fucomi` and were unaffected). Rewriting `fmin*`/`fmax*` with `strictfp` and `@llvm.experimental.constrained.fcmp` eliminated every `cmpltss`/`cmpltsd` instruction in `build/O2/math.o` (verified via `objdump -d`, emitting only quiet `ucomiss`/`ucomisd`/`fucomi`) and added signed-zero selection (`fmin(-0.0, +0.0) == -0.0`, `fmax(+0.0, -0.0) == +0.0`), matching Annex F's ideal behavior (where glibc 2.43's `fminf` is not signed-zero sensitive).
2. **C17 DR 460 `aligned_alloc`.** [src/heap.npk](../src/heap.npk) previously rejected `n % alignment != 0` (the C11 rule). Both glibc 2.43 and musl 1.2.5 implement C17 §7.22.3.1 (DR 460), which dropped the size-multiple requirement. Removing that check while keeping power-of-two alignment validation aligns npklibc with C17 and both native references. As with `calloc` ([calloc.c](calloc.c)) and `ctermid` ([N39](#n39--shell-utilities-and-compiler-library-attributes)), LLVM 20 under `npkcee -O2 -fno-builtin` elides an unused `aligned_alloc(24, 64) == NULL` call and folds it to `0` because `npkcee` omits `"no-builtins"` on external declarations; [tests/c17_conformance.c](../tests/c17_conformance.c) invokes the invalid-alignment failure checks through a volatile function pointer.
3. **Compiler-header include ordering (`ours-then-cc` vs `cc-then-ours`).** Testing all three compilers across both orderings with shared C17 headers plus compiler-owned SIMD intrinsic headers (`<emmintrin.h>`, `<tmmintrin.h>`) revealed four concrete C17 conformance differences when compiler headers precede npklibc:
   - GCC and `npkcee` `<float.h>` hardcode `FLT_ROUNDS` to `1` regardless of `fesetround`, whereas npklibc's `<float.h>` evaluates `(__npk_rounds())`.
   - `npkcee`'s `<stdatomic.h>` omits the six C17 §7.17.4/§7.17.8 addressable function prototypes (and static glibc omits those six symbols from `libc.a`), whereas npklibc's `<stdatomic.h>` and `libc.a` provide all six.
   - GCC's `<stdatomic.h>` adds raw bytes rather than element counts in `atomic_fetch_add`/`atomic_fetch_sub` on `_Atomic(T *)` (GCC PR 64843) and leaves `memory_order` as an anonymous enum, whereas npklibc's `<stdatomic.h>` scales pointer steps by `sizeof(*p)` and names `enum memory_order`.
   - Placing `-isystem include` ahead of `-isystem <compiler-include>` (`ours-then-cc`) gives all three compilers identical C17 semantics while exposing compiler-owned SIMD headers (closing the Package 707 `tmmintrin.h` note).
4. **Hosted `<stdc-predef.h>` pre-inclusion.** Both GCC and `npkcee` skip automatic `<stdc-predef.h>` pre-inclusion when `-nostdinc` is passed, and automatically pre-include `include/stdc-predef.h` when invoked with `--sysroot=<dir>` (no `-ffreestanding`/`-nostdinc`). Clang honors `-include stdc-predef.h`. Leaving `__STDC_IEC_559_COMPLEX__` undefined (matching musl) accurately reflects the omission of optional `_Imaginary` types.
5. **`#undef complex` and `<tgmath.h>`.** C17 §7.3.1p4 explicitly permits `#undef complex` after `<complex.h>`/`<tgmath.h>`. Replacing `complex` with `_Complex` inside [include/tgmath.h](../include/tgmath.h) and [include/complex.h](../include/complex.h) keeps all 60 generic macros working even when a caller undefines `complex` and reuses it as an identifier.

## N42 — C23 delta, QChar generics and optimizer retention

Package 803 closed all 98 open C23 declarations across 16 headers (adding `<stdbit.h>`, `<stdckdint.h>`, 80 public functions and 12 private C23 `%i` scan entry points) and audited versioned namespaces, optimizer retention and negative compile cases across pinned Clang 20.1.8, GCC 15.2 (13.3 in CI) and `npkcee`. No existing C17 hot-path string, allocator or stream loops changed. Four compiler/ABI observations guided the implementation and test harness:

1. **QChar `_Generic` selector must avoid a null pointer constant.** A naive `_Generic((1 ? (p) : (void *)0), const void *: ..., default: ...)` fails on all three compilers: because `(void *)0` is a null pointer constant (C17/C23 §6.3.2.3p3), the composite type of `1 ? (const char *)p : (void *)0` stays `const char *` instead of `const void *`, falling through to `default:` and losing `const`. Using `(1 ? (p) : (void *)(int *)0)` produces a non-null-pointer-constant `void *` with zero integer-to-pointer warnings, so `const T *` promotes to `const void *`, mutable `T *` / string literals / `nullptr` promote to `void *`, `(p)` is evaluated once, and `(fn)` / `#undef fn` remain addressable.
2. **Hosted `-O2` dead-store elimination vs `memset_explicit`.** Under `-ffreestanding`, compilers disable libcall knowledge of `memset` so dead-store probes cannot distinguish `memset` from `memset_explicit`. Compiling the retention probe in hosted mode (`-std=c23 -O2` with neither `-ffreestanding` nor `-fno-builtin`) causes Clang 20, GCC 15 and `npkcee` to fold a dead stack `memset` completely into a bare `ret`, while retaining the `call memset_explicit` instruction on all three compilers. Pairing `c_memset_explicit` in [src/bytes.npk](../src/bytes.npk) with `call void asm sideeffect "", "r,~{memory}"(ptr %value)` in [scripts/abi.py](../scripts/abi.py) guarantees `opt -O2` preserves the vectorized byte-store loop inside `bytes.o` as well.
3. **GCC 15 `<stdckdint.h>` `#include_next` reconciliation.** Unlike Clang's `<stdckdint.h>` (which forwards immediately via `#include_next` before defining macros), GCC 15's `<stdckdint.h>` defines `__STDC_VERSION_STDCKDINT_H__`, `ckd_add`, `ckd_sub` and `ckd_mul` first and then executes `#include_next <stdckdint.h>`. Guarding [include/stdckdint.h](../include/stdckdint.h) with `#undef` before `#define` eliminates `-Wmacro-redefined` errors in `cc-then-ours` include order while staying `-Wundef -Werror` clean.
4. **CI GCC 13 vs local GCC 15 C23 determinism.** Ubuntu 24.04 CI ships GCC 13.3 (which supports `-std=c2x` with `__STDC_VERSION__ == 202000L`, not `-std=c23`, and pre-declares `nullptr_t` inside `cc1` even in strict `-std=c17` with no headers included per GCC PR 111703), alongside pinned Clang 20.1.8 (full `-std=c23` and clean C17 `nullptr_t`). Running pinned Clang first in C23 and `<stddef.h>` isolation loops and probing `extern int nullptr_t;` with `-nostdinc` in [tests/profile_checks.py](../tests/profile_checks.py) guarantees clean C17/C23 coverage and byte-for-byte fault diagnostics between local GCC 15 and hosted CI GCC 13.

## N43 — POSIX option groups, LFS64 aliases and consumer compatibility

Package 804 added 16 headers, 128 public symbols and 3 private helpers, closing all remaining open inventory entries (zero open headers and zero open declarations in [roadmap/inventory.json](../roadmap/inventory.json)) while classifying `<ndbm.h>`/`dbm_open` and `unistd.h:crypt` as explicitly `unsupported` optional groups. No existing hot-path byte, allocator or math loops changed. Five implementation and consumer observations stood out:

1. **Nitpick string literals are slice-backed, not NUL-terminated.** Taking `".".ptr =>! wild uint8->` and passing it to `c_strlen` or `c_strcmp` walks past the literal into adjacent `.rodata` constants (reproduced immediately in `strfmon` under the `C` locale where `".".ptr` ran straight into `"-"` / `"nan"` / `"inf"`). Always use explicit byte lengths (`c_memcpy`/`c_strncmp` + explicit NUL checks) when reading Nitpick string literals through `.ptr`, as fixed across [monetary.npk](../src/monetary.npk), [intl.npk](../src/intl.npk) and [legacy_db.npk](../src/legacy_db.npk).
2. **Split-stack `alloca` placement in callback trampolines.** Placing `alloca [132 x i64]` in a non-entry basic block of `twalk` in [core.ll](../src/x86_64/core.ll) caused LLVM 20 to emit an undefined `__morestack_allocate_stack_space` call (the same interaction documented in [N26](#conditional-allocation-in-a-split-stack-function)), immediately caught by `tests/run.py:artifacts()`. Keeping every `alloca` in the `entry:` block eliminates the helper call at both `-O0` and `-O2`.
3. **GNU `strverscmp` integral vs non-digit boundary.** Comparing `"9"` against `"a1"` showed that the longest-digit-run tiebreaker must require BOTH strings to begin a non-zero digit run (`'1'..'9'`) at the digit-sequence start `dp`, not merely `!= '0'`. Verified against glibc 2.43 across all 24,336 pairs of 0–3 character strings over `{'0', '1', '9', 'a', '.'}` with zero sign mismatches.
4. **Upstream `dash 0.5.12` LFS64 and `--enable-glob` behavior.** With `__NPK_LFS64` aliases and 72-byte `glob_t`/`glob64_t` (`gl_flags`, `GLOB_NOMAGIC`, `GLOB_NOCHECK`), `dash`'s self-hosted Autoconf `configure` detects `stat64`, `glob64` and `open64` natively as `yes` with zero `#define *64` fallbacks in `config.h`, leaving only 6 non-Linux/withdrawn `no` lines (`gawk`, cross-compiling, 3 `minix/config.h` checks, withdrawn `sigsetmask`). Building `dash --enable-glob` links native `glob64`/`globfree64` and passes the 157-byte POSIX shell corpus; upstream `dash/src/expand.c` gates its `GLOB_ALTDIRFUNC` callback setup behind `#ifdef __GLIBC__`, so npklibc's `GLOB_ALTDIRFUNC` trampoline is verified directly in [tests/posix_options.c](../tests/posix_options.c).
5. **Linux `SIOCATMARK` OOB semantics.** On Linux TCP sockets, `recv(..., MSG_OOB)` reads the urgent byte without advancing `tp->copied_seq` past `tp->urg_seq`, so `sockatmark()` remains `1` until the following ordinary byte is consumed, transitioning `0 -> 1 -> 0` once stream reading crosses the mark.

## N44 — Byte and string SIMD dispatch, allocator tcache and stream hot paths

Paired measurements from January 2, 2027 on the Intel Xeon Gold 6146 guest (`3.20 GHz`, AVX2 + BMI1 + OSXSAVE), Linux `7.0.0-56-generic`, GCC `15.2.0`, LLVM/Clang `20.1.8`, [Nitpick 2ab8d2c4](https://github.com/alternative-intelligence-cp/nitpick/commit/2ab8d2c4b258d516400371dc8211d513b915d3cf), glibc `2.43` and musl `1.2.5-3build1`. Baseline `base-804` is the clean pre-805 build at `1d067b7`. All microbenchmarks compile statically at `-O2` with `-fno-builtin`, pin to a single logical CPU (`0` or `3`), rotate library order each round, discard one warm-up round and report the median of seven measured rounds.

Raw CSV datasets: [CPU 0 microbenchmarks](2027-01-02-perf805-cpu0.csv), [CPU 3 microbenchmarks](2027-01-02-perf805-cpu3.csv), [isolated bulk byte ops](2027-01-02-perf805-bulk.csv), [SQLite 3.50.4](2027-01-02-perf805-sqlite.csv), [Lua 5.4.7](2027-01-02-perf805-lua.csv), [zlib 1.3.1 minigzip](2027-01-02-perf805-apps.csv).

### Code size (`base-804` vs tuned `-O2`)

Outlining cold allocator/stream slow paths with `--force-attribute` in [scripts/build.sh](../scripts/build.sh) shrank `core.o`, `libc.a`, `libc-pie.a` and `libnpkc.so.1` by ~35–53 KiB, more than offsetting the dual-path SSE2+AVX2 helpers in `bytes.o` (`+2,190 B`) and `strings.o` (`+1,313 B`).

| Artifact | Metric | `base-804` | Tuned `O2` | Delta |
| --- | --- | ---: | ---: | ---: |
| `bytes.o` | `.text` (B) | 2,853 | 5,043 | +2,190 |
| `strings.o` | `.text` (B) | 4,270 | 5,583 | +1,313 |
| `core.o` | `.text` / `dec` (B) | 314,696 / 343,140 | 279,401 / 307,973 | −35,295 / −35,167 |
| `pthreads.o` | `.text` (B) | 86,725 | 86,769 | +44 |
| `libc.a` | archive size (B) | 1,503,328 | 1,455,522 | −47,806 |
| `libc-pie.a` | archive size (B) | 1,511,622 | 1,459,016 | −52,606 |
| `libnpkc.so.1` | `.text` / file (B) | 889,855 / 979,960 | 854,666 / 947,064 | −35,189 / −32,896 |
| Static `minigzip` | ELF file (B) | 172,832 | 181,616 | +8,784 (musl 150,168; glibc 957,664) |

### Paired microbenchmarks (median ns/op, 7 interleaved rounds)

`npklibc-sse2` forces the baseline SSE2 fallback path (`__npk_cpu_caps = 1`) on the same binary without recompiling.

| Operation | Bytes | CPU | `base-804` | `npklibc-avx2` | `npklibc-sse2` | `glibc` | `musl` | Speedup (`base/avx2`) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `memcpy` | 64 | 0 | 6.55 | 5.26 | 5.45 | 4.98 | 8.85 | 1.24× |
| `memcpy` | 2,048 | 0 | 45.01 | 22.08 | 44.80 | 22.67 | 24.11 | 2.04× |
| `memcpy` | 4,096 | 0 | 95.16 | 38.91 | 88.88 | 43.83 | 33.15 | 2.45× |
| `memcpy` | 65,536 | 0 | 2,103.81 | 1,218.42 | 1,702.52 | 2,402.91 | 2,493.72 | 1.73× |
| `memcpy` | 65,536 | 3 | 2,596.23 | 1,636.51 | 2,389.23 | 2,987.51 | 2,564.28 | 1.59× |
| `memmove-bwd` | 64 | 0 | 46.39 | 5.56 | 5.49 | 5.31 | 61.88 | 8.34× |
| `memmove-bwd` | 2,048 | 0 | 1,151.30 | 35.06 | 52.31 | 23.41 | 725.78 | 32.84× |
| `memmove-bwd` | 4,096 | 0 | 2,350.91 | 60.25 | 93.66 | 43.19 | 1,274.08 | 39.02× |
| `memset` | 64 | 0 | 8.31 | 2.87 | 2.86 | 1.93 | 5.80 | 2.89× |
| `memset` | 2,048 | 0 | 45.11 | 18.57 | 35.31 | 17.24 | 20.40 | 2.43× |
| `memset` | 65,536 | 0 | 1,872.82 | 1,002.62 | 1,522.26 | 2,140.96 | 2,325.36 | 1.87× |
| `memcmp` | 64 | 0 | 11.27 | 7.99 | 7.99 | 8.12 | 22.60 | 1.41× |
| `memcmp` | 2,048 | 0 | 147.62 | 27.99 | 62.04 | 20.19 | 736.85 | 5.27× |
| `memcmp` | 65,536 | 0 | 4,313.73 | 1,286.17 | 2,392.52 | 1,316.96 | 22,198.95 | 3.35× |
| `memchr` | 64 | 0 | 35.09 | 4.55 | 5.95 | 3.13 | 12.61 | 7.72× |
| `memchr` | 2,048 | 0 | 1,149.73 | 22.88 | 67.33 | 16.29 | 289.91 | 50.25× |
| `memchr` | 65,536 | 0 | 35,759.02 | 689.04 | 1,628.34 | 599.14 | 8,738.11 | 51.90× |
| `memrchr` | 2,048 | 0 | 1,180.30 | 46.58 | 61.73 | 17.56 | 712.42 | 25.34× |
| `strlen` | 64 | 0 | 21.69 | 8.08 | 9.69 | 7.03 | 8.46 | 2.68× |
| `strlen` | 2,048 | 0 | 606.59 | 21.63 | 37.71 | 17.25 | 134.64 | 28.04× |
| `strlen` | 65,536 | 0 | 18,909.37 | 582.92 | 1,095.05 | 577.85 | 4,073.90 | 32.44× |
| `strlen` | 65,536 | 3 | 19,502.15 | 584.71 | 1,265.94 | 760.48 | 4,812.29 | 33.35× |
| `strchr` | 2,048 | 0 | 1,101.94 | 37.38 | 144.77 | 21.66 | 235.75 | 29.48× |
| `strcmp` | 2,048 | 0 | 851.81 | 48.96 | 98.20 | 28.03 | 696.93 | 17.40× |
| `strcmp` | 8,192 | 0 | 3,262.87 | 172.72 | 379.71 | 92.00 | 2,746.90 | 18.89× |
| `strcpy` | 2,048 | 0 | 692.56 | 40.64 | 72.86 | 24.31 | 217.87 | 17.04× |
| `alloc-st` | 64 | 0 | 35.34 | 19.22 | — | 6.27 | 295.31 | 1.84× |
| `alloc-st` | 2,048 | 0 | 35.62 | 19.12 | — | 22.53 | 221.15 | 1.86× |
| `alloc-st` | 65,536 | 0 | 35.22 | 19.12 | — | 23.64 | 14,835.90 | 1.84× |
| `alloc-mt4` | 64 | 0 | 130.62 | 12.50 | — | 10.18 | 340.07 | 10.45× |
| `alloc-mt4` | 2,049 | 0 | 125.14 | 12.34 | — | 147.29 | 390.25 | 10.14× |
| `alloc-mt4` | 2,049 | 3 | 155.11 | 36.71 | — | 157.13 | 378.38 | 4.23× |
| `alloc-mixed` | 0 | 0 | 43.60 | 49.25 | — | 44.29 | 654.83 | 0.89× |
| `alloc-mixed` | 0 | 3 | 45.06 | 49.06 | — | 53.38 | 790.11 | 0.92× |
| `realloc-grow` | 240 | 0 | 184.37 | 101.04 | — | 109.03 | 559.85 | 1.82× |
| `fputc-st` | 1 | 0 | 18.77 | 7.90 | — | 3.10 | 3.10 | 2.38× |
| `putc_unlocked` | 1 | 0 | 6.71 | 4.86 | — | 1.76 | 3.26 | 1.38× |
| `fread-st` | 64 | 0 | 53.45 | 38.91 | — | 25.73 | 71.69 | 1.37× |
| `fwrite-st` | 64 | 0 | 52.24 | 38.92 | — | 25.36 | 73.49 | 1.34× |
| `getline-st` | 64 | 0 | 60.27 | 71.86 | — | 26.39 | 82.36 | 0.84× |
| `snprintf` | 2,048 | 0 | 852.75 | 364.21 | — | 133.41 | 684.52 | 2.34× |

**Transparently reported slower microbenchmark rows.** Two narrow single-threaded microbenchmarks slowed slightly compared to `base-804` while real applications improved across the board:
- `alloc-mixed` (`43.60 -> 49.25 ns` on CPU 0; `45.06 -> 49.06 ns` on CPU 3, still ahead of glibc's `53.38 ns` on CPU 3) and the Lua allocator harness `mixed` (`71.11 -> 84.36 ns` vs glibc `70.58 ns` / musl `613.72 ns`): widening from 16 to 32 segregated bins with `nonempty` bitmask maintenance and the `__npk_shared[3]` threaded check adds a few instructions on short single-threaded mixed-size churn that already hit the first bin in `base-804`, in exchange for `1.84×` faster single-threaded `alloc-st` (beating glibc at `>= 2,048 B`), `1.82×` faster `realloc-grow` (beating glibc), and `10.1–10.5×` faster 4-thread `alloc-mt4` (`11.9×` faster than glibc at `2,049 B`).
- `getline-st(64)` (`60.27 -> 71.86 ns` on CPU 0, still faster than musl `82.36 ns`): the 32-byte SWAR alignment prologue in `stream.npk:through` adds setup overhead on short 64-byte lines inside a pre-buffered stream, whereas longer lines and `snprintf(2048)` (`2.34×` faster on CPU 0, `2.48×` faster on CPU 3) benefit directly from the 32-byte SWAR loop.

### 2,047 / 2,048 / 2,049 boundary check (isolated bulk byte ops)

From [2027-01-02-perf805-bulk.csv](2027-01-02-perf805-bulk.csv) (median ns/op): every tuned byte operation is flat across the 2 KiB boundary (zero jump between 2,047, 2,048 and 2,049 bytes) and beats both glibc and musl on `memcpy` at 2 KiB–64 KiB and `memcmp` (`equal`/`last`) at 64 KiB.

| Operation | 2,047 B (`base` -> `npk` / `glibc`) | 2,048 B (`base` -> `npk` / `glibc`) | 2,049 B (`base` -> `npk` / `glibc`) | 65,536 B (`base` -> `npk` / `glibc` / `musl`) |
| --- | --- | --- | --- | --- |
| `memcpy+0` | 49.90 -> 19.96 / 21.70 | 51.60 -> 19.41 / 21.43 | 49.80 -> 19.45 / 21.43 | 2,106.2 -> 1,264.4 / 1,451.7 / 1,284.0 |
| `memcpy+1` | 50.74 -> 21.41 / 22.46 | 49.73 -> 21.25 / 21.99 | 48.17 -> 21.48 / 22.49 | 2,098.1 -> 1,201.6 / 1,391.5 / 1,462.9 |
| `memset+0` | 49.63 -> 19.05 / 17.74 | 49.70 -> 18.34 / 17.05 | 47.91 -> 18.85 / 20.40 | 1,985.3 -> 1,113.1 / 2,328.1 / 2,348.3 |
| `equal+0` | 98.85 -> 25.09 / 19.69 | 97.21 -> 24.02 / 19.27 | 96.09 -> 24.27 / 19.89 | 3,248.9 -> 1,274.6 / 1,306.6 / 21,445.5 |
| `last+1` | 99.78 -> 26.53 / 25.43 | 105.44 -> 26.25 / 25.31 | 97.37 -> 26.48 / 25.79 | 4,036.9 -> 1,205.0 / 1,777.2 / 21,435.3 |

### Paired real-application results

| Application / workload | Metric | `base-804` | Tuned `npklibc` | `glibc` | `musl` | Change vs `base-804` |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| **SQLite 3.50.4** `insert` (64 B) | ns/row | 1,120.7 | 937.6 | 840.8 | 2,002.9 | −16.3% (2.14× faster than musl) |
| **SQLite 3.50.4** `insert` (2,048 B) | ns/row | 7,573.3 | 6,317.4 | 3,369.6 | 21,807.8 | −16.6% (3.45× faster than musl) |
| **SQLite 3.50.4** `insert` (2,049 B) | ns/row | 7,610.9 | 6,300.1 | 3,704.7 | 22,016.6 | −17.2% (3.49× faster than musl) |
| **SQLite 3.50.4** `lookup` (8,193 B) | ns/op | 4,754.0 | 4,397.8 | 4,383.3 | 6,038.7 | −7.5% (within 0.3% of glibc) |
| **SQLite 3.50.4** `rollback` (64 B) | ns/op | 271.6 | 249.6 | 256.5 | 407.8 | −8.1% (beats glibc by 2.7%) |
| **SQLite 3.50.4** `rollback` (8,193 B) | ns/op | 4,891.4 | 4,189.0 | 4,170.2 | 7,637.0 | −14.4% (within 0.5% of glibc) |
| **SQLite 3.50.4** `sort` (64 B) | ns/row | 277.3 | 245.8 | 211.2 | 363.8 | −11.4% |
| **SQLite 3.50.4** `sort` (2,048 B) | ns/row | 285.7 | 264.1 | 212.9 | 368.8 | −7.5% |
| **Lua 5.4.7** `concat` (2,047 / 2,048 / 2,049 B) | ns/op | 738.6 / 753.8 / 750.3 | 619.2 / 616.8 / 622.7 | 568.4 / 564.1 / 569.7 | 2,113 / 1,515 / 1,656 | −16.2% to −18.2% |
| **Lua 5.4.7** `read-number` | ns/op | 347.7 | 259.5 | 232.8 | 260.8 | −25.4% (beats musl) |
| **Lua 5.4.7** `constructs` | s | 1.706 | 1.593 | 1.355 | 2.152 | −6.6% (1.35× faster than musl) |
| **zlib 1.3.1 `minigzip`** compress (2.52 MiB) | ms | 25.62 | 25.13 | 26.96 | 25.99 | −1.9% (beats glibc and musl) |
| **zlib 1.3.1 `minigzip`** decompress (2.52 MiB) | ms | 4.75 | 4.04 | 3.87 | 8.65 | −14.9% (2.14× faster than musl) |

### Architectural and compiler notes

1. **`FS+424` vs `FS+432` separation.** `FS+424` (`local[31]`) is owned by [modules.npk](../src/modules.npk) for the runtime module page (`dlopen`/`dlerror`/late TLS). Growing `tls.Thread` from 432 to 448 bytes (`local[34]`) gave the multi-threaded allocator `tcache` dedicated `FS+432` (`local[32]`) with 16-byte alignment preserved.
2. **Baseline `rep bsfl` encoding.** On baseline `x86-64` (`-bmi`), LLVM 20 lowers `llvm.cttz.i32(x, i1 true)` to `f3 0f bc` (`rep bsfl`), which executes as `bsf` on pre-BMI1 CPUs and is displayed as `tzcnt` by `objdump`. The static ISA audit in [tests/run.py](../tests/run.py) therefore permits `tzcnt` while rejecting all AVX/AVX2/BMI2/SSE4 mnemonics outside `*_avx2`.
3. **`-Bsymbolic` and `__npk_cpu_caps`.** Because `libnpkc.so.1` links with `-Bsymbolic`, shared executables referencing `__npk_cpu_caps` directly (such as [tests/perf_guards.c](../tests/perf_guards.c)) must compile with `-fPIC` so they access the shared library's slot through the GOT rather than a copy relocation.
4. **Compiler libcall attribute inference (`npkcee -O2 -fno-builtin`).** Because `npkcee -O2 -fno-builtin` omits `"no-builtins"` on external declarations (same root cause as [N39](#n39--shell-utilities-and-compiler-library-attributes) and [N41](#n41--c17-conformance-audit-and-compiler-header-reconciliation)), LLVM 20's `InferFunctionAttrs` marks `declare i64 @strlen(ptr)` as `memory(argmem: read)` (forwarding a non-volatile `__npk_cpu_caps = 0` store across `strlen("probe")`) and marks `malloc`/`free` as dead-allocation pairs (folding `trap_mt_double_free` to a bare `ret`). Declaring `extern volatile int __npk_cpu_caps;` and routing intentional trap calls through volatile function pointers in [tests/perf_guards.c](../tests/perf_guards.c) and [research/perf805.c](../research/perf805.c) prevents both optimizations on all compilers.

### Reproduce Package 805 measurements

```sh
# Save a pre-805 snapshot into build/bench/base-804 before applying 805, then build -O2:
scripts/build.sh -O2
for cpu in 0 3; do
    python3 research/perf805.py --base build/bench/base-804 --cpu "$cpu" \
        --out "build/bench/perf805_cpu${cpu}.csv"
done
python3 research/sqlite_bench.py --base build/bench/base-804 --out build/bench/perf805_sqlite.csv
python3 research/sqlite_bench.py --bytes --base build/bench/base-804 --out build/bench/perf805_bulk.csv
python3 research/lua_bench.py --previous build/bench/base-804 --out build/bench/perf805_lua.csv
```

## N45 — Relocatable versioned sysroot, pkg-config and reproducible release bundles

Package 806 adds [VERSION](../VERSION) (`0.8.0`), [scripts/install.sh](../scripts/install.sh), [scripts/uninstall.sh](../scripts/uninstall.sh), [scripts/release.sh](../scripts/release.sh) and [tests/release_checks.py](../tests/release_checks.py). No library runtime code changed, so no benchmark shift applies. Running `scripts/release.sh --verify-reproducible --source-date-epoch=1704067200` across two separate clean `-O2` builds produced bit-for-bit identical `build/release/npklibc-0.8.0-x86_64-linux-npk.tar.gz` bundles (**1,384,552 bytes**, **164 sorted tar members**, `0:0` ownership, SHA-256 `5bfad7aad54f8e9f4a9b7d0679ecc529184fbc595d60556f4b68fb9c24bb885f`). Four packaging and toolchain observations guided the design:

1. **Relocatable `pkg-config` + multi-version reproducibility.** Using `prefix=${pcfiledir}/../..` in all four `.pc` files (`npklibc.pc`, `npklibc-0.8.0.pc`, `npklibc-pie.pc`, `npklibc-shared.pc`) and `SELF_REAL="$(readlink -f "$0")"` in the `bin/npk-*` wrappers makes both installed prefixes and unpacked release tarballs 100% relocatable with zero embedded staging paths. Two clean installs into distinct temporary directories produce identical `.pc` files, wrappers, `METADATA`, `MANIFEST.sha256` and `.tar.gz` archives. Unversioned `npk-cc` and `npklibc*.pc` follow `sysroot/x86_64-linux-npk/current`, while `npk-cc-0.8.0` and `npklibc-0.8.0.pc` stay pinned to `0.8.0`; uninstalling the newest version rolls `current` and unversioned `.pc` `Version:` fields back so older coexisting versions remain verifiable via `sha256sum -c`.
2. **Driver-mediated static, static PIE and shared flags across GCC, Clang and `npkcee`.** Passing `-no-pie` alongside `-static` triggers Clang's `-Wunused-command-line-argument`, whereas `-static -nostdlib` alone produces a fixed `ET_EXEC` with zero warnings across GCC, Clang and `npkcee --ld-path=npkld`. Similarly, `-nostdlib -Wl,-static,-pie,--no-dynamic-linker,-z,text,-z,now,-z,relro,-z,pack-relative-relocs,--gc-sections` works identically with zero warnings across all three compilers and linkers (`ld.lld`, `ld.bfd`, `npkld`) for static PIE.
3. **Deterministic 8-byte empty POSIX stub archives (`lib{m,pthread,dl,rt}.a`).** Because math, pthreads, `dlopen` and real-time clock symbols all reside in `libc.a`/`libc-pie.a`/`libnpkc.so.1`, installing four 8-byte `!<arch>\n` empty archives alongside `-L${libdir}` lets standard caller build systems pass `-lm`, `-lpthread`, `-ldl` and `-lrt` with GCC, Clang and `npkcee` across `ld.lld`, `ld.bfd` and `npkld` without linking any host library or introducing archive timestamps.
4. **System-prefix refusal.** `check_safe_prefix()` in [scripts/common.sh](../scripts/common.sh) normalizes paths through `os.path.normpath` before rejecting `/`, `/usr`, `/usr/local`, `/lib*`, `/etc`, `/bin`, `/sbin` and relative paths (for both `--prefix` and effective `$DESTDIR$PREFIX`), enforcing the [roadmap policy](../roadmap/README.md) never to overwrite host system libraries.

## N46 — Multi-target ABI feasibility, LLVM split-stack omission and binary compatibility

Package 807 closes the 75-package roadmap with an empirical multi-target and binary-compatibility evaluation in [docs/feasibility.md](../docs/feasibility.md) backed by runnable probes in [tests/abi_probes.c](../tests/abi_probes.c), [tests/bincompat_probe.c](../tests/bincompat_probe.c) and [tests/abi_feasibility.py](../tests/abi_feasibility.py). No library runtime code changed, so no benchmark shift applies. Four empirical findings directly govern any future multi-target work:

1. **LLVM 20 `"split-stack"` silently disappears on AArch64 and RISC-V.** Running `llc -mtriple=<triple>` on a minimal `"split-stack"` function confirmed that x86 targets emit genuine stack-limit checks (`cmpq %fs:112` on `x86_64`, `cmpl %gs:48` on `i386`, `cmpl %fs:64` on `x32`, each branching to `__morestack`), whereas `aarch64-unknown-linux-gnu` and `riscv64-unknown-linux-gnu` emit `.note.GNU-split-stack` with **zero stack-limit check and zero `__morestack` call**. Because Nitpick relies on `"split-stack"` for `StackExhausted` (`D-305`), porting Nitpick and `npklibc` to AArch64 or RISC-V requires an alternative stack-overflow mechanism (such as inline stack probing plus guard pages or compiler-emitted checks against `tpidr_el0`/`tp`), not just retargeting IR triples.
2. **Ecosystem target asymmetry (`i386` vs `aarch64`).** Live sister-tool probes confirmed `npkcee -m32` (`target triple = "i386-unknown-linux-gnu"`), `npkasm -f elf32` (`ELF32 EM_386`) and `npkar` already support `i386`, whereas pinned `npkc` (`2ab8d2c4`, no `--target`, hardcoded `x86_64-unknown-linux-gnu`), `npkld` (`NPKLD-CLI-003`/`NPKLD-ELF-002`) and `npkdebug` are strictly `ELF64` x86-64. Meanwhile `aarch64` is LP64 (avoiding ILP32 pointer/header breakage) but lacks support in `npkc`, `npkcee`, `npkasm`, `npkld` and `npkdebug`, shifts `long double` from 80-bit x87 to 113-bit IEEE `binary128`, switches TLS from Variant II to Variant I, and removes 26 legacy x86-64-only syscalls (61 `sys(...)` call sites in `src/*.npk`) absent from Linux's `asm-generic` table.
3. **32-bit `time64` and `include/` LP64 coupling.** Compiling current `include/` under `clang --target=i386-unknown-linux-gnu` collapses `sizeof(int64_t)` and `sizeof(time_t)` to 4 bytes (Y2038 overflow), `sizeof(struct stat)` to 80 bytes and `sizeof(jmp_buf)` to 44 bytes. Auditing `src/*.npk` identified 551 raw `sys(...)` sites across 47 files (184 distinct x86-64 syscall numbers, including 24 `time64`-affected syscalls across 74 sites). Any future 32-bit port must be `time64`-only (Linux ≥5.1 `*_time64` + `statx`).
4. **Empirical binary-compatibility gap (`glibc` and `musl`).** Running [tests/bincompat_probe.c](../tests/bincompat_probe.c) across `npklibc`, `glibc 2.43` and `musl 1.2.5` showed **12 of 30** core public types differ in size/alignment from both native libraries (`pthread_cond_t`, `pthread_rwlock_t`, `pthread_barrier_t`, `pthread_attr_t`, `sem_t`, `jmp_buf`, `sigjmp_buf`, `sigset_t`, `struct sigaction`, `struct termios`, `regex_t`, `struct aiocb`), alongside incompatible internal `FILE`/`pthread_mutex_t`/`FS` layouts and glibc's 3,123 versioned exports across 42 `GLIBC_*` tags, 65 `IFUNC`s and 779 `__*`/`_IO_*`/`*_chk` symbols. Drop-in binary compatibility is explicitly rejected in favor of source-level rebuilds via [Package 806's relocatable sysroot](../docs/abi.md#versioned-sysroot-pkg-config-and-release-packaging).

## N47 — Short paths for the remaining math calls

After N18 and N19 only ordinary binary64 inputs of some functions had a short path. Every other call took the 128-bit one and cost 200 to 850 ns, and the error functions cost 6.7 µs over a wide range. Most of `float` is now served by the binary64 kernels, and the kernels cover wider ranges. See [the implementation notes](../docs/abi.md#real-functions).

Local run on 2027-01-02, CPU 13, Xeon Gold 6146, Linux 7.0.0-56-generic, GCC 15.2, `-O2`. [math_paths.c](math_paths.c) times 256 random operands per range and keeps the best of five batches. Each figure is the median CPU time in ns per call of five interleaved rounds ([raw data](2027-01-02-math-paths.csv)). Other work was running on the machine. Before is commit `a6f966d`.

| Call | Range | Before | After | musl | glibc |
| --- | --- | ---: | ---: | ---: | ---: |
| `sinf` | -0.7 to 0.7 | 198.8 | 11.8 | 7.2 | 5.6 |
| `asinf` | -0.7 to 0.7 | 499.9 | 27.6 | 7.6 | 12.1 |
| `atanf` | -0.7 to 0.7 | 350.7 | 22.0 | 7.9 | 10.3 |
| `sin` | -0.7 to 0.7 | 8.7 | 9.2 | 7.1 | 10.4 |
| `erf` | -0.7 to 0.7 | 93.1 | 15.1 | 8.0 | 36.2 |
| `fma` | -0.7 to 0.7 | 120.2 | 68.3 | 18.7 | 5.6 |
| `fmaf` | -0.7 to 0.7 | 123.7 | 7.0 | 6.3 | 5.6 |
| `sin` | 0.8 to 100 | 207.5 | 20.7 | 15.3 | 13.4 |
| `cos` | 0.8 to 100 | 206.3 | 20.5 | 15.6 | 13.2 |
| `tan` | 0.8 to 100 | 369.2 | 35.8 | 23.3 | 17.1 |
| `sinf` | 0.8 to 100 | 204.6 | 24.8 | 12.4 | 8.0 |
| `logf` | 0.8 to 100 | 356.2 | 18.8 | 7.9 | 6.9 |
| `powf` | 0.8 to 100 | 518.9 | 44.3 | 13.4 | 11.1 |
| `cbrtf` | 0.8 to 100 | 842.9 | 20.1 | 9.3 | 9.8 |
| `log2` | 0.8 to 100 | 356.5 | 19.5 | 10.3 | 8.0 |
| `log10` | 0.8 to 100 | 359.0 | 21.6 | 14.1 | 11.9 |
| `log1p` | 0.8 to 100 | 362.1 | 18.2 | 13.1 | 13.3 |
| `pow` | 0.8 to 100 | 36.9 | 40.2 | 23.5 | 18.6 |
| `pow y+20` | 0.8 to 100 | 521.6 | 41.4 | 23.7 | 18.7 |
| `lgamma` | 0.8 to 100 | 686.9 | 108.2 | 16.8 | 37.2 |
| `tgamma` | 0.8 to 100 | 832.3 | 712.1 | 86.2 | 69.4 |
| `csqrt` | 0.8 to 100 | 591.1 | 76.2 | 23.3 | 22.0 |
| `rint` | 0.8 to 100 | 162.8 | 5.7 | 5.7 | 5.6 |
| `lrint` | 0.8 to 100 | 163.0 | 5.7 | 5.7 | 5.6 |
| `nearbyint` | 0.8 to 100 | 105.1 | 13.1 | 11.7 | 5.6 |
| `modf` | 0.8 to 100 | 112.0 | 8.9 | 5.7 | 5.9 |
| `fmod` | 0.8 to 100 | 10.4 | 11.4 | 11.8 | 15.1 |
| `remquo` | 0.8 to 100 | 49.3 | 52.2 | 13.6 | 19.5 |
| `feraiseexcept` |  | 63.7 | 5.7 | 6.8 | 61.5 |
| `expf` | -10 to 10 | 249.8 | 28.5 | 7.5 | 6.6 |
| `expm1` | -10 to 10 | 251.9 | 17.6 | 16.6 | 14.2 |
| `sinh` | -10 to 10 | 342.5 | 28.6 | 22.3 | 21.2 |
| `tanh` | -10 to 10 | 417.4 | 42.9 | 21.6 | 18.4 |
| `asinh` | -10 to 10 | 622.3 | 38.9 | 20.1 | 22.9 |
| `erf` | -10 to 10 | 6,691.5 | 32.0 | 17.9 | 27.1 |
| `erfc` | -10 to 10 | 6,684.1 | 31.9 | 27.0 | 58.4 |
| `cexp` | -10 to 10 | 514.5 | 423.1 | 27.9 | 24.7 |
| `clog` | -10 to 10 | 722.3 | 60.1 | 34.2 | 43.3 |
| `casinh` | -10 to 10 | 1,677.8 | 1,522.4 | 73.5 | 82.7 |
| `sin` | 1e300 to 9e307 | 206.6 | 143.6 | 119.4 | 58.9 |
| `j0` | 0 to 60 | – | 2,046.1 | 66.0 | 50.7 |
| `y0` | 0 to 60 | – | 4,941.4 | 65.3 | 51.3 |
| `jn(5)` | 0 to 60 | – | 2,417.2 | 145.7 | 119.0 |
| `j0` | 64 to 1000 | – | 2,211.6 | 69.0 | 51.8 |
| `y1` | 64 to 1000 | – | 2,215.2 | 68.9 | 51.9 |
| `yn(20)` | 64 to 1000 | – | 2,416.0 | 177.5 | 151.6 |

- **Slower.** `sin` on small arguments, `pow`, `fmod` and `remquo` cost about 0.5 to 3.5 ns more than before. `pow` and `sin` check a wider range, and `fmod` tests for a domain error.
- **Still far behind.** Bessel functions have no short path and take 14 to 76 times as long as musl. `casinh` and the other complex inverses, complex power, gamma above 1, log gamma between 0.91 and 8, `long double`, directed rounding modes and `float` complex calls use the wide path. The branch cuts of the complex inverses and the unit circle need their own error bound before they can have a kernel.
- **Size.** Text grew from 56,830 to 73,164 bytes in `trans.o`, from 118,093 to 191,758 in `advanced.o`, which includes the Bessel functions, and from 11,073 to 11,953 in `math.o`.
- **Rounding a `float` from a `double`.** Rounding twice is wrong only when the first result lands on a midpoint of the second format. The margin of 2^10 binary64 units around midpoints and representable values is far above the error of any kernel, so the value and the inexact flag are both certain. The first version of `powf` checked its range on the high part of the logarithm alone. 96 of 8 million results were wrong, all with a base next to one and a large exponent. A random corpus missed them. Compare the short and wide paths directly, on millions of inputs, before trusting a guard.
- **The flags of a refused attempt.** A kernel raises inexact before it knows whether it will finish. The MXCSR value read to find the rounding mode also holds the flags from before, and only calls that fall back pay to write it back.
- **Raising a flag.** `feraiseexcept` reloaded the whole x87 environment, which takes about 60 ns on this processor. An `ldmxcsr` is enough to raise a flag, and a `stmxcsr` to read one.

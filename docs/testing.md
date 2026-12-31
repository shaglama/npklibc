# Testing and compiler feedback

The [queue](../roadmap/work.md) records the acceptance test for each change. A C test should work with three separate links. Keep the C input and optimization flags consistent, select each library's own headers and startup, and turn off builtins for function tests. Verify the npklibc binary has no interpreter, shared dependency or unresolved reference. Keep tests for optimizer-generated calls too.

## Choosing the expected answer

Compare bytes including embedded zeros, status, relative pointer offsets within the same object, sentinels, file positions and error numbers where specified. Normalize comparison signs and predicate truth. Avoid undefined calls and pointer comparisons across unrelated objects. Fix locale and timezone. If the reference libraries disagree, reduce the case and consult the relevant standard. Separate unspecified outcomes from implementation choices. Compare numerics against a high-precision reference as well as checking the floating environment. Keep seeds and exact bytes for any failure.

## A Nitpick test bed

Classify discrepancies as npklibc, language/compiler, runtime, standard library, tool, harness, or unknown. Minimize at the lowest layer that reproduces them. For example, keep a standalone Nitpick caller alongside a C case if the same issue occurs without the C adapter. Compare O0 and O2, the emitted IR, machine code and observable results before assigning blame.

Keep a small case under [research](../research/README.md) and record it in [the findings log](../research/findings.md). Include versions, exact commands, expected and actual output, first divergent input, impact, diagnosis confidence and a regression test. Give any workaround a removal condition and a named test. Keep affected code narrow. Avoid hiding a fault by weakening checks or accepting a reference mismatch. Review every open entry on a compiler or library bump. Keep the old measurement and append the new one, including improvements. No edits to sibling checkouts.

## Performance method

Time identical C workloads with the public entry points. Use the same compiler, flags, machine and affinity, a warm-up, several interleaved repetitions and an observed result. Record CPU, kernel, compiler versions, runtime pin, corpus, sizes and raw samples. Compare the median and spread against **each** reference. Include empty, tiny, unaligned, cache-sized, page-crossing and larger inputs, early and late differences, and 2047, 2048 and 2049. Measure construction in Nitpick separately. Track time per call, bulk throughput, executable size, memory footprint and syscall counts when relevant.

Use a working target of within 10% of the faster reference on representative workloads, and investigate repeatable regressions over 5% outside run-to-run noise. Publish individual slow cases. Recheck on a second CPU before generalizing. These are tuning goals. Hosted CI checks correctness and keeps noisy timing thresholds out of merges. Require an unchanged differential corpus, guard pages, the checked build and measured benefit before adopting a faster path.

## Running the checks

Run `scripts/test.sh` from the checkout. The hosted [workflow](../.github/workflows/ci.yml) runs that same command on every pull request and push to main. One GitHub-hosted Ubuntu 24.04 job gets read-only repository access and uses SHA-pinned checkout and cache actions without saved credentials. No project secrets are needed.

- [Setup](../.github/ci/setup-tools.sh) verifies the five Noble LLVM packages before installing them on the runner. NASM, GCC, binutils, Python and glibc development files are distribution tools. The compiler is built from its pinned commit. The bootstrap IR, compiler executable and runtime object are checked on every use. All direct downloads and cache inputs are checked against [pins.env](../.github/ci/pins.env). Remove a corrupt file from `.tools/` or move the directory aside and rebuild. Investigate an unexpected hash before changing a pin.
- For a local cold or warm setup trial with LLVM already installed, use `NPKLIBC_CI_SKIP_APT=1 .github/ci/setup-tools.sh`. This checks the downloads without installing packages. The normal local build needs no sudo. `scripts/reference.sh` unpacks musl afresh and verifies the upstream [QOI source](https://github.com/phoboslab/qoi/tree/ffb2d2cb74a1de60819b21b939f7209aa53e91c1) under `.tools/qoi/`. Neither is used to build the archive.
- The [plan check](../scripts/check-plan.py) requires earlier prerequisites and a path to the last review. Builds at O0 and O2 verify the ABI. Two optimized builds must give identical objects for startup and identical archives. A deliberately changed signature must fail.
- [run.py](../tests/run.py) checks exports, references, independent headers and the linked ELF. Smoke tests cover argv, environment, stack alignment, both immediate exits, errno, binary I/O, an intentional stack trap and protected pages. [compare.c](../tests/compare.c) checks a byte model and writes a deterministic trace. The first mismatch identifies a byte offset. A failed C assertion returns its source line. Keep the three traces in `build/O0/` or `build/O2/` for investigation.
- `scripts/suite.sh` and `scripts/bench.sh` run locally. The hosted job has no sibling checkouts and makes no claim about benchmarking or static analysis. Use `scripts/suite.sh` on a machine that permits tracing child processes.

## Stage 1 evidence

- [types.c](../tests/types.c) checks layouts with GCC and, locally, Clang and npkcee. [profiles.c](../tests/profiles.c) requires extension names to be hidden in strict mode. [map.c](../tests/map.c) runs inaccessible and unmapped reads in separate processes.
- [heap.c](../tests/heap.c) replays 12,000 seeded operations across 96 slots and checks every byte retained during resize. Test both sides of the 64 KiB policy, multiplication overflow and unsuccessful growth. Child address-space limits force actual kernel failures. [pressure.c](../tests/pressure.c) checks that the environment stays intact on failure and that an aliased name survives until removal finishes.
- [numbers.c](../tests/numbers.c) emits 29,376 bytes covering signed and unsigned values, end offsets and range errors for 17 inputs in 36 base modes. [binary.c](../tests/binary.c) checks both C17 and C2x. [text.c](../tests/text.c) checks 128,961 short substring searches against a simple model, then repeated prefixes up to 100,000 bytes.
- [util.c](../tests/util.c) tests aggregate returns, random seed replay and nested sort callbacks. [finish.c](../tests/finish.c) checks handler order, registration inside a handler, status, assertion output and SIGABRT. Capacity, recursive exit and the inherited blocked and ignored signal are tested as local policies.
- [pixels.py](../tests/pixels.py) has an independent one-pixel QOI answer and four round trips. Compare every decoded byte to the original RGBA input and every encoded byte across libraries. The [failure harness](../tests/pixel_fail.c) counts live allocations after injecting failures in input allocation, growth and the codec. The normal executable also runs under a memory limit. The [local suite run](../tests/suite.py) rebuilds the demo with npkcee and compares the encoded stream to GCC with glibc.

## Stage 2 evidence

[The file runner](../tests/run.py) starts each file test in a fresh directory under the build tree. It checks child status and reports any names left behind. The test host needs Linux pipes, symlinks, sparse files, a writable temporary directory and `/dev/full`. The memory failure cases limit the child address space to 24 MiB.

- [descriptors.c](../tests/descriptors.c) checks optional mode arguments, flag getters, a lock pointer, duplicated descriptors, a full nonblocking pipe, sparse 5 GiB offsets, metadata through symlinks and exclusive temporary creation.
- [streams.c](../tests/streams.c) compares block counts, offsets, pushback, read-ahead, append writes, error indicators and reopen behavior across all three libraries. [standard.c](../tests/standard.c) checks binary stdin, stderr and the order of normal termination. [buffering.c](../tests/buffering.c) also checks local retry behavior after partial output, prompts, delayed close errors, descriptor ownership and reuse.
- [memory.c](../tests/memory.c) checks anonymous files, embedded zeros, 2,047 through 2,049 bytes, a 131,071-byte line, growing output with a hole, and fixed buffers. [memlimits.c](../tests/memlimits.c) forces exhaustion for both dynamic APIs. [guards.c](../tests/guards.c) checks every delimiter value at eight alignments with the buffer ending at a protected page, with a match and without one.
- [file_programs.py](../tests/file_programs.py) compares the [copy example](../examples/copy.c) across files and pipes and checks the actual output of the upstream QOI file helpers after close. The QOI inputs include short headers, a bad signature and decoded pixels from the independently linked glibc encoder. A link to `/dev/full` tests reporting of output errors. Repeat locally with `scripts/suite.sh` for the npkcee build.
- [The stream benchmark](../research/streams.c) runs locally as part of `scripts/bench.sh`. See the [results and library differences](../research/findings.md). It is outside hosted CI.

## Proving failure paths

When adding a gate, change one input on a disposable branch and verify failure in the intended step. Check the log for the expected diagnostic. A download outage or compiler crash cannot prove a result comparison worked. Keep planted faults out of main, close the test PR, delete its branch and record the results on the real PR.

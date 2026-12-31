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

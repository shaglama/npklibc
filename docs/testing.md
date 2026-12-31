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

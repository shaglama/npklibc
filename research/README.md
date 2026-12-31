# Which calls do real programs need?

On 2026-12-30 we inspected eight existing optimized executables from the C compiler's project tests. To repeat with a read-only copy of those outputs, run `python3 research/imports.py ../npkcee/build/projects` here. It calls `nm`, never the programs. No sibling is required for the library or CI.

| Example | QOI | xxHash | LZ4 | minigzip | cJSON | chibicc | Lua | SQLite shell |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Distinct undefined names versioned GLIBC_* | 14 | 15 | 24 | 34 | 27 | 56 | 96 | 133 |

We saw 203 distinct names across the sample. Seven programs import each of `memcpy`, `free`, `fread` and `stdout`. Six import each of `malloc`, `memset`, `strcmp`, `strlen`, `exit`, `fclose`, `fwrite` and `stderr`. Five import `fprintf` and `fflush`. That makes byte operations, allocation, streams and formatting the shortest route to running useful programs. A small terminal demo can run even earlier using `write`.

These are counts of executables, not call frequencies. Optimization, header macros, the test drivers and link flags affect the list. The list includes math, pthread and glibc startup details, misses inlined calls and data defined by copy relocations, and cannot establish source compatibility. Rebuild from source against our headers to claim a project. In particular, implementing `__libc_start_main` just because every binary imports it would solve the wrong problem.

## What the Nitpick pin permits

A file containing only `pub func:len = int64(wild uint8->:p) never fails` with a byte scan compiles without a Nitpick main. At the [compiler revision](https://github.com/alternative-intelligence-cp/nitpick/tree/2ab8d2c4b258d516400371dc8211d513b915d3cf) its IR accepts a pointer and returns `{ i64, i32 }`. Even a non-failing function carries the error slot. A public Nitpick declaration alone cannot serve as a C definition. See [type rules](https://github.com/alternative-intelligence-cp/nitpick/blob/2ab8d2c4b258d516400371dc8211d513b915d3cf/meta/specs/TYPE_REFERENCE.md) and [runtime entry, stack limit and memory exports](https://github.com/alternative-intelligence-cp/nitpick/blob/2ab8d2c4b258d516400371dc8211d513b915d3cf/runtime/npkrt.ll).

Use a small checked adapter, inspect the final ELF and test both optimization levels after every pin change. An upstream language improvement can replace the adapter when it passes the same tests. Keep any compiler reproducer here. The suite and compiler checkouts are inputs only.

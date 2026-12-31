# Nitpick findings

Use one entry per reduced example. Distinguish a suspected bottleneck from a demonstrated fault. Add a link to a report if one is filed separately.

## N01 — string construction around 2048 bytes

**Reported, runtime performance.** The team reports a slowdown for long strings and is working on a builder. Compare a single concatenation around the boundary with C byte operations of the same lengths. Check both content and timing. These are different operations. A C scan is a control for a general length effect, never a performance target for allocating a string.

Revisit when a builder is available at the compiler pin. Compare identical output bytes, end-to-end build time, copies and allocations on incremental construction, then test any replacement against the old path. Keep both the original probe and the before/after numbers.

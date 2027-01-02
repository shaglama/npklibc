# Accuracy of the real functions

On 2027-01-02 every npklibc result in the two runs was within one representable step of MPFR. The regular corpus contains 56,956 results. The larger run contains 1,160,752, including many of the same cases. These are measured maxima over the tested operands. A proof of correct rounding for every input remains open.

## Reading the results

One step means moving once to the adjacent representable value in the destination format. For the x87 format remove the explicit integer bit before measuring distance and ignore the six padding bytes. The test rejects a different sign or a disagreement involving zero, infinity or NaN, even when the encodings are adjacent. It also rejects invalid x87 encodings. See the [test procedure](../docs/testing.md#real-math-against-mpfr).

Each cell is the worst distance in **regular / larger** runs. Directed groups combine rounding toward zero, toward positive infinity and toward negative infinity. The linked reports preserve an input at the maximum for every group, including groups where all results matched exactly.

| Function | float nearest | float directed | double nearest | double directed | long double nearest | long double directed |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `exp` | 0 / 0 | 0 / 0 | 0 / 1 | 0 / 0 | 0 / 0 | 0 / 0 |
| `exp2` | 0 / 0 | 0 / 0 | 0 / 1 | 0 / 0 | 0 / 0 | 0 / 0 |
| `expm1` | 0 / 0 | 0 / 0 | 0 / 1 | 0 / 0 | 0 / 0 | 0 / 0 |
| `log` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 1 / 1 |
| `log2` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `log10` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `log1p` | 0 / 0 | 0 / 0 | 0 / 1 | 0 / 0 | 0 / 0 | 0 / 0 |
| `pow` | 0 / 0 | 1 / 1 | 1 / 1 | 1 / 1 | 1 / 1 | 1 / 1 |
| `cbrt` | 0 / 0 | 0 / 0 | 0 / 1 | 0 / 0 | 0 / 0 | 0 / 0 |
| `hypot` | 0 / 0 | 0 / 0 | 1 / 1 | 0 / 0 | 0 / 0 | 0 / 0 |
| `sin` | 0 / 0 | 0 / 0 | 1 / 1 | 0 / 0 | 0 / 0 | 0 / 0 |
| `cos` | 0 / 0 | 0 / 0 | 1 / 1 | 0 / 0 | 0 / 0 | 0 / 0 |
| `tan` | 0 / 0 | 0 / 0 | 1 / 1 | 0 / 0 | 0 / 0 | 0 / 0 |
| `asin` | 0 / 0 | 0 / 0 | 1 / 1 | 0 / 0 | 0 / 0 | 0 / 0 |
| `acos` | 0 / 0 | 0 / 0 | 0 / 1 | 0 / 0 | 0 / 0 | 0 / 0 |
| `atan` | 0 / 0 | 0 / 0 | 0 / 1 | 0 / 0 | 0 / 0 | 0 / 0 |
| `atan2` | 0 / 0 | 0 / 0 | 1 / 1 | 0 / 0 | 0 / 0 | 0 / 0 |

## Operands and raw results

The [regular report](2027-01-02-trans-npklibc.csv) was identical for GCC and Clang callers at both optimization levels. The [larger report](2027-01-02-trans-stress.csv) was identical for GCC at both levels. The npkcee caller has not been rerun on this version. Mode 0 means nearest even, 1 toward zero, 2 upward and 3 downward. Operands are exact hexadecimal integers times a power of two, in C argument order. The last two fields are the returned and expected bytes in little-endian order.

Examples include `sin(-0.75)` in double precision, which differs from nearest-even MPFR by one step. The test includes normal and subnormal endpoints, adjacent inputs at powers of two, the exponential range limits, large powers with a base near one, quadrant boundaries, small angles near both axes and trig arguments through the largest finite x87 value. Separate C assertions check signed zeros, infinities, NaNs, domain and pole handling and selected flags.

The regular run also records [glibc 2.43](2027-01-02-trans-glibc.csv) and [musl 1.2.5](2027-01-02-trans-musl.csv) with GCC at O2. Of 102 groups, 22 for glibc and 29 for musl exceeded the project threshold. These counts include 13 and 21 groups respectively marked `class` for a sign, zero or nonfinite mismatch. For example, when rounding toward zero, the exact sine of the negative minimum subnormal lies between that input and negative zero. Both reference builds returned the input for single precision while MPFR and npklibc produced negative zero. The groups count distinct functions, types and mode classes. They do not measure how frequently an application would see a difference.

## What the earlier corpus missed

The run of 2026-12-31 had 36,092 regular results and found no error above one step. Its reports are still in this folder. A review and denser sweeps of the same library found these. Each is fixed, and the regular corpus now has an input that fails on the old archive.

| Function | Where | Worst error, units in the last place |
| --- | --- | ---: |
| `acos` | below 2^-34, where it returned π/2 and dropped the argument | about 2^18 |
| `acosl` | the same, and next to one | about 2^29, and 127 |
| `asin` | near 2^-7 | 1.92 |
| `atan` | near 2^-7 | 1.73 |
| `atan2` | small ratios | 1.58 |
| `tan` | near π/4 | 1.53 |

On the wide path `hypot` was also one step off for some exact lengths in directed modes, and raised inexact for them.

An error below 1.5 units stays within one step. The sweeps of the short kernels now peak at 1.18 units for `hypot`, 1.03 for `tan`, at most 0.82 for the other trig functions and at most 0.55 for exponentials, logarithms, powers and cube roots. For binary32, 3 to 8 million inputs per function gave the same value, flags and `errno` on the short and the wide path.

## Bessel functions

[bessel.py](../tests/bessel.py) gives every result of `j0`, `j1`, `jn`, `y0`, `y1` and `yn` equal to MPFR: 8,644 in the [regular run](2027-01-02-bessel-npklibc.csv) and 85,588 in the [larger one](2027-01-02-bessel-stress.csv), in all four rounding modes, including both doubles around each of the first zeros. Large orders, where MPFR is too slow, were compared with an independent integer recurrence. The largest error was 0.495 units. Both references exceed one step in all 12 groups: see [glibc](2027-01-02-bessel-glibc.csv) and [musl](2027-01-02-bessel-musl.csv).

## Reproduce

Run from the repository root with the [test dependencies](../README.md#test-it) installed. The suite commands require the six local sibling binaries.

```sh
scripts/test.sh
python3 tests/trans_oracle.py build/O0/trans-npklibc-gcc build/O2/trans-npklibc-gcc
python3 tests/bessel.py build/O0/bessel-npklibc-gcc build/O2/bessel-npklibc-gcc
scripts/suite.sh
python3 tests/trans_oracle.py build/suite/trans-npklibc-npkcee
```

The standard driver writes `.csv` beside each executable. The longer sweep writes `.stress.csv` there. The pseudorandom generator uses a separate fixed seed for each precision. See [the implementation notes](../docs/abi.md#real-functions) and [the findings log](findings.md) for reduction, optimization and performance details.

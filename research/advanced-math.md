# Hyperbolic, special and complex accuracy

Package 505 adds 12 real and 22 complex operations in each of the three C formats. This report records the observed maxima for the static x86-64 Linux build. The test thresholds apply to the named inputs. Hard rounding cases and all combinations of exceptional operands remain open.

## How to read the results

[The driver](../tests/advanced.py) compares the result bytes from isolated C processes. MPFR uses the target precision, exponent limits and subnormal rounding for the real calls. Complex calls use GNU MPC with 192-bit components. Each component then passes through MPFR at the destination precision and range. A finite-precision intermediate can still be ambiguous extremely close to a midpoint.

A step is the distance between adjacent representable values, skipping the explicit x87 integer bit. The gates require identical results for `fma`, `remquo` and the signed low three quotient bits. Other results may differ by one step. A different sign, zero or infinity is recorded as `inf` and always fails for npklibc. These rules also cover an unexpected negative zero.

Each report row gives a function or component, precision (`f`, `d`, `l`), count, worst distance, rounding mode, operands, observed bytes and expected bytes. Modes 0 through 3 mean nearest even, toward zero, upward and downward. The inputs are hexadecimal integer significands times powers of two, with `-0` preserved. Output bytes are little endian. For the quotient field the stream encodes the signed residue plus eight in a single byte. The first four complex families return real values. Their C assignments also check the resulting positive imaginary zero.

## Regular run

On 2027-01-02 each caller produced 52,408 real results including quotient fields, and 11,210 complex components in nearest mode. The table counts groups by their largest observed distance. There are 39 real groups and 132 complex groups. A single disagreement can put a whole group outside the bound.

| Caller and report | Exact | One step | More than one finite step | Sign, zero or infinity |
| --- | ---: | ---: | ---: | ---: |
| [npklibc real](2027-01-02-special-npklibc.csv) | 33 | 6 | 0 | 0 |
| [npklibc complex](2027-01-02-complex-npklibc.csv) | 119 | 13 | 0 | 0 |
| [glibc 2.43 real](2027-01-02-special-glibc.csv) | 26 | 1 | 8 | 4 |
| [glibc 2.43 complex](2027-01-02-complex-glibc.csv) | 39 | 57 | 33 | 3 |
| [musl 1.2.5 real](2027-01-02-special-musl.csv) | 9 | 4 | 8 | 18 |
| [musl 1.2.5 complex](2027-01-02-complex-musl.csv) | 35 | 15 | 24 | 58 |

The npklibc reports agreed across GCC and Clang at O0 and O2. The npkcee caller has not been rerun on this version. The reference runs use GCC at O2. The inputs deliberately favor boundaries, so the counts cannot predict how often an application sees an error. For example, both references returned a small nonzero real part for the square root of a negative real expressed as a half power. MPC gives zero. Our half-power path uses the principal square root. The musl build also lost the side of a cut for some inverse functions and returned infinities for the square root of a pair of maximum finite long doubles. Keep the two reference runs independent.

[Real assertions](../tests/special.c) check signed zeros, poles, NaNs, overflow, underflow, invalid operations, exact cancellation and changes of rounding mode. [Complex assertions](../tests/complex.c) exercise cuts, projection, limiting values and selected flags. [Generic calls](../tests/generic.c) test promotion, pointer and scale arguments, function pointers and single evaluation. The [ABI notes](../docs/abi.md#special-and-complex-functions) describe the arithmetic and remaining limitations.

## Larger run

The [real sweep](2027-01-02-special-stress.csv) and [complex sweep](2027-01-02-complex-stress.csv) increase the random sample with a fixed seed per precision. They include extra points inside the short binary64 intervals. The real sweep produced 614,284 checks, with 28 groups exact and 11 at one step. For the 189,850 complex components, 116 groups were exact and 16 reached one step. GCC at O0 and O2 produced identical reports. During development, the real sweep found a two-step error at `lgamma(0x1ff2b6590d7db3p-53)`. The last cell before one now uses the extended path and the input runs in CI.

Denser sweeps in January 2027 found more binary64 errors above 1.49 units in the last place, where a result can be two steps away: `erf` near 0.0936 (1.49), `atanh` near 0.094 (1.53) and `lgamma` between 0.94 and 0.969 (1.67). Next to its negative zeros `lgamma` and `lgammal` cancelled: 3,932 units at `lgamma(-0x1.3a7fc9600f86cp+1)`, and about 10^8 in the extended format. All are fixed and have inputs in the regular corpus. The short kernels now peak at 0.88 units for the hyperbolic functions, 0.79 for the error functions and 1.17 for the complex ones, and `lgamma` at 1.34 near 0.906.

Run from the checkout with the [test dependencies](../README.md#test-it) installed. The last two commands need local builds of the sister tools.

```sh
scripts/test.sh
python3 tests/advanced.py build/{O0,O2}/{special,complex}-npklibc-gcc
scripts/suite.sh
python3 tests/advanced.py build/suite/{special,complex}-npklibc-npkcee
```

Each invocation writes the maxima to `.csv` or `.stress.csv` next to the test executable. See [the performance log](findings.md) for the separate timing experiment.

# npklibc

[![CI](https://github.com/shaglama/npklibc/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/shaglama/npklibc/actions/workflows/ci.yml)

An experimental C standard library written in [Nitpick](https://github.com/alternative-intelligence-cp/nitpick). The first target is static C programs on x86-64 Linux. We use real programs to exercise the language and track where its compiler, runtime and standard libraries can improve.

Start with the [roadmap](roadmap/README.md), [implementation queue](roadmap/work.md) and [coverage](roadmap/coverage.md). The [program survey](research/README.md) explains the order. See [testing](docs/testing.md) and [findings](research/findings.md) for how we compare with glibc and musl.

Licensed under [Apache 2.0](LICENSE).

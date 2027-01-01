# Building Phalanx BB

The source is C++17 (Stockfish 19 plus `src/phalanx/`), built with GNU Make and GCC or Clang. There is nothing to
download: no network file, no generated code (the evaluation's tables are in the tree).

## 1. Quick start

| System | Commands | Result |
|---|---|---|
| Linux (GCC or Clang), the BSDs | `cd src && make -j build` | `src/phalanx-bb` |
| macOS (Xcode command-line tools, or Homebrew GCC with `COMP=gcc CXX=g++-15`) | `cd src && make -j build` | `src/phalanx-bb` |
| Windows: MSYS2, in the **MinGW64** shell (`pacman -S make mingw-w64-x86_64-gcc`) | `cd src && make -j build` | `src/phalanx-bb.exe` (static, runs without MSYS2) |
| Windows, cross-compiled from Linux/macOS (MinGW-w64 installed) | `cd src && make -j build COMP=mingw ARCH=x86-64-popcnt` | `src/phalanx-bb.exe` |

Then `./phalanx-bb bench` must end with **`Nodes searched  : 3126235`** (the engine's signature, §3).

## 2. Options of `make`

| Variable | Values | Default |
|---|---|---|
| `ARCH` | `native` (this computer's CPU), `x86-64`, `x86-64-popcnt` (SSE4.2 + POPCNT, PCs since about 2009), `x86-64-bmi2` (+ PEXT: Intel Haswell and later, AMD Zen 3 and later), `armv8` (64-bit ARM: Linux, Android, Windows on ARM), `apple-silicon`, `general-64`, `general-32` | `native` |
| `COMP` | `gcc`, `clang`, `mingw` | `clang` on macOS and the BSDs, else `gcc` |
| `CXX` | the compiler command, e.g. `g++-15` | from `COMP` |
| `LTO` | `yes` (link-time optimisation), `no` | `yes` (with Clang outside macOS only if the `lld` linker is installed) |
| `EXTRACXXFLAGS`, `EXTRALDFLAGS` | added to the compiler / linker flags | — |

Targets: `build` (default), `bench` (build, then run the bench), `strip`, `install` (`PREFIX=/usr/local`),
`clean`, `help`. **Run `make clean` after changing `ARCH`, `COMP` or the flags**: objects are not rebuilt when only
the command-line variables change.

For a binary to give to others, pick a named `ARCH` (`native` uses instructions of the build machine only).
`x86-64-bmi2` is slower than `x86-64-popcnt` on AMD before Zen 3 (slow PEXT there).

Unlike Stockfish's Makefile there are no SIMD variants (AVX2, AVX-512, NEON…): they only speed up the neural
network, which this engine does not have. The CPU features that matter are 64 bits, POPCNT and (optionally) PEXT.

## 3. The bench signature

`bench` searches Stockfish's 47 benchmark positions to depth 13 with 16 MB hash and 1 thread and prints the number
of nodes. The search and the evaluation are deterministic, so the number is the same on every system, compiler and
`ARCH`: **3,126,235**. A different number means the engine plays differently — a broken build, or a change that
alters the search or the evaluation. Checked: Apple clang 21 and GCC 15 (macOS arm64); `native`, `apple-silicon`,
`armv8`, `general-64`; `x86-64`, `x86-64-popcnt`, `x86-64-bmi2` (x86-64 builds run under Rosetta 2); Windows 11 with MSYS2
MinGW64 g++ 16.2 (`x86-64-popcnt`, static `.exe` run from cmd and Git Bash).

## 4. Continuous integration and releases

`.github/workflows/build.yml` builds on every push with GitHub Actions and fails unless `bench` gives 3,126,235:

| Runner | Builds |
|---|---|
| `ubuntu-latest` | GCC `x86-64`, `x86-64-popcnt`, `x86-64-bmi2` (linked statically: they run on any Linux distribution); Clang `x86-64-popcnt` (a compiler check only, not released) |
| `ubuntu-24.04-arm` | GCC `armv8` (static) |
| `macos-latest` | Clang `apple-silicon` |
| `macos-latest` | Clang `x86-64-popcnt` for Macs with an Intel processor: cross-compiled with `-arch x86_64 -mmacosx-version-min=10.15`, benched under Rosetta 2 (GitHub's `macos-15-intel` runners never took the job on 2026-12-12: "not acquired by Runner … after multiple attempts") |
| `windows-latest` (MSYS2 MinGW64) | GCC `x86-64`, `x86-64-popcnt`, `x86-64-bmi2` (static `.exe`) |

Each job also runs a short UCI session, strips the binary and packs it with `README.md`, `Copying.txt` and `AUTHORS`
(`.tar.gz` for Linux and macOS, which keeps the executable bit; `.zip` for Windows), kept as a downloadable artifact
of the run.

**Releases.** Pushing a tag whose name starts with `v` builds everything as above and, only if every job passed,
publishes a GitHub release of that tag with all nine packages and `SHA256SUMS.txt`:

```
git tag v1.0
git push origin v1.0
```

Before tagging a new version, change `version` in `src/misc.cpp` (the engine's `id name`). Release binaries are not
code-signed: on macOS, Gatekeeper may need `xattr -d com.apple.quarantine phalanx-bb-macos-*`.

## 5. Running

Phalanx BB is a UCI engine: register `phalanx-bb` (or `.exe`) in a chess GUI. From a terminal:

```
./phalanx-bb
uci
position startpos moves e2e4
go depth 20
eval
quit
```

A command on the command line (`phalanx-bb bench`) is run once, then the engine exits. Options that start with `-` are
ignored (since 1.0.1). **In 1.0 they made the engine exit at once**: Arena was seen starting it with the original
Phalanx's `-l+ -t32768 -r900` (TalkChess, 2026-12-31), and it then waited for an answer to `uci` that never came. With
1.0, clear the engine's command-line parameters in the GUI.

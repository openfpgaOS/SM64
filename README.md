# PocketSM64

Super Mario 64 on the Analogue Pocket, using the SM64 PC port, the
openfpgaOS RISC-V runtime and its os30 hardware triangle renderer.
The current game view is 320 × 240. Pocket audio and Dock support are retained.

This is a **source-only project**. Supply your own Super Mario 64 ROM to build
the application for your device. Do not redistribute the resulting ELF or SD
tree; see [DISTRIBUTION.md](DISTRIBUTION.md).

## Build the normal Pocket version

Use the North American, big-endian Super Mario 64 (U) ROM:

| Field | Value |
|---|---|
| File | `src/sm64/sm64/baserom.us.z64` |
| Size | 8,388,608 bytes |
| SHA-1 | `9bef1128717f958171a4afac3ed78ee2bb4e86ce` |

The build uses GNU Make, Python 3 and host C tools for asset conversion.
The SDK uses its Docker firmware image and GCC 13.2 toolchain for RISC-V
compilation. Keep that compiler for the frozen renderer profiles; do not
suppress missing-profile or coverage-mismatch errors.

From the repository root:

```sh
sha1sum src/sm64/sm64/baserom.us.z64
make -C src/sm64 -j4
```

The default is the normal configuration:
`PROFILE=0 PERF_DIAG=0 GEOMETRY=1 GEOMETRY_REFERENCE=0`.
It uses the tracked renderer profiles and has no performance panel or UART
profiler. The build produces `.obj/sm64/app.elf` and assembles a local SD tree
at `build/pocket/sm64/`. Asset extraction happens locally from your ROM.

To copy that tree to your own mounted Pocket card:

```sh
make -C src/sm64 copy
```

Building and copying are separate from publishing a release. The SM64
`package` target and release publisher refuse binary distribution.

## Retained normal runtime

The qualified normal app and bundled os30 core are the SM64 pair recorded in
[PERFORMANCE-TEST.txt](PERFORMANCE-TEST.txt):

| Artifact | SHA-256 |
|---|---|
| Normal `app.elf` | `fff132a5ee34d625a279fbf612e4abe54faa122fe519b386130f5ee230dfe63b` |
| `runtime/pocket/os30.rbf_r` | `b1083c26b99c063684b411af1299e3b820c69f025ce6ee0003f6d7d4ab93a8e4` |
| `runtime/pocket/os.bin` | `054abd4b3d2c57d55b4ecec23f2fcaa3703206db3df14ebe7793c22941d34ef7` |

The selected hardware is configured at 100 MHz. Its retained physical review
reports slow-corner estimates of 91.75 and 90.33 MHz; **100 MHz timing closure
was not established**. These estimates are not measured game FPS.

Only `os30.rbf_r` and `loader.bin` are selected by this game's core metadata.
Other bitstreams and backups in `runtime/pocket/` are historical inputs;
they are not extra SM64 menu variants. Do not replace the selected core with
a Quake2-specialized image merely because both are named os30.

The current SM64 renderer uses hardware feature detection and fallbacks.
That is not qualification for another core: os20/os25, a new cache layout or
a different GPU feature set needs separate application, rendering, audio and
hardware validation. This checkout selects os30.

## Diagnostic builds

These modes use separate object directories and are explicit opt-ins:

| Command | Purpose |
|---|---|
| `make -C src/sm64 PERF_DIAG=1` | F11 performance panel; Select+L+R freezes/unfreezes the snapshot |
| `make -C src/sm64 PROFILE=1` | Detailed UART profiling |
| `make -C src/sm64 GEOMETRY=0` | CPU geometry fallback experiment |
| `make -C src/sm64 GEOMETRY_REFERENCE=1` | Geometry reference experiment |

Diagnostic and fallback modes are not the qualified normal PGO build.
Each `make` invocation assembles the same local SD-tree destination, so run
the normal build again before copying a normal release to your device.
See [PERFORMANCE-TEST.txt](PERFORMANCE-TEST.txt) and
[src/sm64/pgo/README.txt](src/sm64/pgo/README.txt) for measurement limits and
profile provenance. [GEOMETRY-TRIAL.txt](GEOMETRY-TRIAL.txt) is historical.

## Controls

| Button | Action |
|---|---|
| D-pad / left stick | Move |
| A | Jump |
| B | Attack / dive |
| X | Punch |
| L1 | Crouch / ground pound |
| R1 | Camera mode |
| Start | Pause |

## Local verification and cleanup

```sh
make check-dist
(cd runtime && md5sum -c MANIFEST)
python3 tools/check_sm64_optimization.py --sanitize
```

The ROM-free regression suite covers rendering, matrix math, audio scheduling,
voices and draw ordering. These checks do not replace an on-device gameplay test.

| Target in `src/sm64/` | Effect |
|---|---|
| `make assets` | Extract/generate assets from your ROM |
| `make test` | Build the desktop SDL2 smoke-test executable |
| `make clean` | Remove current build outputs |
| `make distclean` | Also remove the generated build tree |
| `make assets-clean` | Also remove extracted assets; retain your ROM |

ROM files, extracted media and application binaries are ignored by Git.
Use tracked-source exports rather than archiving the working directory, which
may contain your ROM, saved games and private local builds.

## SD layout

```
Cores/ThinkElastic.SM64/
    os30.rbf_r
    loader.bin
    core.json and other metadata
Assets/sm64/common/
    sm64.elf
    os.bin
    bank.ofsf
Assets/sm64/ThinkElastic.SM64/
    sm64.json
Platforms/
    sm64.json
```

Save slots are described in `dist/sm64/Cores/ThinkElastic.SM64/data.json`.
Do not include existing user saves in a distributable source tree.

## Source layout

- `src/sm64/`: application Makefile, Pocket adaptation and vendored SM64 port.
- `src/sdk/`: bundled SDK headers, musl and platform integration.
- `runtime/`: retained local runtime artifacts and their manifest.
- `dist/sm64/`: Pocket metadata and launch configuration.
- `tools/tests/`: ROM-free regression fixtures.

FPGA synthesis sources and timing experiments live in the companion
`openfpgaCore` repository. This checkout does not have the obsolete
`src/firmware` or `src/fpga` build paths.

## License and provenance

`REUSE.toml`, `LICENSES/`, `LICENSE` and `NOTICE` record the applicable
per-file terms. This project's own source uses Apache-2.0; the vendored
decompilation, Fast3D renderer, ROM-derived media and bundled runtime have
separate terms described in [DISTRIBUTION.md](DISTRIBUTION.md).

Super Mario 64 is © 1996 Nintendo Co., Ltd. This project is not affiliated
with, endorsed by or sponsored by Nintendo.

Thanks to the SM64 port and decompilation projects, the SpinalHDL RISC-V
projects and the Analogue openFPGA framework.

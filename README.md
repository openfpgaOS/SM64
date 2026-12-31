# PocketSM64

Super Mario 64 on the Analogue Pocket, using the SM64 PC port, the
openfpgaOS RISC-V runtime and its os30 hardware triangle renderer.
The game view is 640 × 480 with a texture filter; 400 × 300, 320 × 240 and no filter
are in the core's menu. Pocket audio and Dock support are retained.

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
It uses the tracked execution profile of the whole game (see
[src/sm64/pgo/README.txt](src/sm64/pgo/README.txt)) and has no performance
panel or UART profiler. The build produces `.obj/sm64/app.elf` and assembles a local SD tree
at `build/pocket/sm64/`. Asset extraction happens locally from your ROM.

To copy that tree to your own mounted Pocket card:

```sh
make -C src/sm64 copy
```

Building and copying are separate from publishing a release. The SM64
`package` target and release publisher refuse binary distribution.

## Runtime: the standard os30 of SDK 1.3.0

SM64 runs on the standard os30 image of openfpgaOS SDK 1.3.0 (core 1.3.0, seed
4): the Half-Life profile with CPU and GPU at 95 MHz and SDRAM at 158.3 MHz.
Every path inside the FPGA passes timing (+0.162 ns setup, +0.082 ns hold).

The memory connections miss the calculated worst-case timing at 158.3 MHz, and
that speed has only been tested on one Pocket. If yours crashes or shows
picture errors, build SM64 1.1.0 (tag `sm64-v1.1.0`, memory at 142.5 MHz) or
1.0.3 (commit `1cdd1b3`, 95 MHz) instead.

| Artifact | SHA-256 |
|---|---|
| `runtime/pocket/os30.rbf_r` | `24cd35b7aa0e9c88f77348fbe7d60587f60917361ca8864420be4d547ce94cb3` |
| `runtime/pocket/os.bin` | `7638b2cc816420bd527aea4e8a13fd0052d8b5276a3e3fc544b0dc29c4a9d7af` |

Since SDK 0.9.10 the image lacks several features of the os30 before it, and SM64 renders
around them:

| Removed from os30 | What SM64 does now |
|---|---|
| Texture mirroring (G_TX_MIRROR: Mario's shadow, star/circle transitions) | Samples a pre-mirrored copy of the texture with a doubled wrap mask; same texels as the RDP |
| texel*C+D combiner (`OF_HW_GPU_COMBINE`; Goddard's title-screen head) | Two passes with the new fragment state 0x60: complemented texture x SHADE, then texture x PRIM added with depth EQUAL. Without 0x60: per-vertex colour |
| N64-style VI output filter | Dropped; the LCD shows the frame buffer as rendered (sharper, more aliasing) |
| 0x4B colour-index triangles, 8-bit span pixels | Only used by the palettized fallback for cores without `OF_HW_GPU_VCOLOR` |
| Depth prefetch, early-Z capture, 8-word depth window | No app change; the GPU spends more time per depth-tested pixel |

Only `os30.rbf_r` and `loader.bin` are selected by this game's core metadata.
Other bitstreams and backups in `runtime/pocket/` are historical inputs;
they are not extra SM64 menu variants.

The renderer keeps hardware feature detection and fallbacks. That is not
qualification for another core: os20/os25 or a different GPU feature set
needs separate application, rendering, audio and hardware validation.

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

## Resolution and texture filter

**Resolution** in the core's menu (Analogue button, Core Settings) offers
640x480 (the default), 400x300 and 320x240, each with or without the bilinear
texture filter. In simulation, 640x480 ran at 23 to 36 fps depending on the
level.

During play, Select + Start changes the resolution and Select + L turns the
filter on or off, until you quit.

The menu also holds the Analogizer settings of the os30 core.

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

With a ChisLink in the link port, one Xbox Wireless Controller works as player 1,
without the dock. It connects by itself after the start, which can take 30 seconds.
The first time, hold its pair button until the light blinks fast.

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

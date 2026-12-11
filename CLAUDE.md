# Project Instructions

Super Mario 64 is now an **openfpgaOS SDK custom core** (a self-contained fork
of the openfpgaSDK). It builds a single `app.elf` that runs on the shared
openfpgaOS **os30** bitstream (`runtime/pocket/os30.rbf_r`) — there is no longer
a per-core FPGA project. The game code lives under `src/sm64/`:

- `src/sm64/sm64/` — the SM64 PC-port engine (assets compiled in)
- `src/sm64/pocket/` — openfpgaOS platform backends (`of_video`/`of_input`/
  `of_audio` via `wm_pocket.c` / `controller_pocket.c` / `audio_pocket.c`,
  entry in `main_of.c`, fixed-point matrix math in `fx32_mtx.c`)
- `src/sm64/sm64/src/pc/gfx/gfx_gpu.c` — the Full-GPU renderer (os30 hardware
  vertex-triangle path via `src/sdk/include/of_gpu.h`)
- `src/sdk/`, `runtime/`, `scripts/`, `dist/sdk/` — vendored SDK (don't edit)
- `dist/sm64/` — this core's config (Cores/Platforms/Assets JSON)

## Build & Testing Workflow

After making changes to the firmware or renderer:

1. **Build the core** (RISC-V `app.elf` + SD-card tree under `build/pocket/sm64/`):
   ```bash
   cd src/sm64 && make
   ```

2. **Deploy to the Analogue Pocket** (auto-detects the SD card):
   ```bash
   cd src/sm64 && make copy
   ```
   Then boot the Pocket and select the SM64 core.

3. **Package a distributable ZIP:** `cd src/sm64 && make package`

4. **Desktop smoke build (optional, SDL2):** `cd src/sm64 && make test` → `./app_pc`

The build defines `TARGET_OPENFPGA`. The renderer draws RGB565 truecolor
(RGB565 textures, per-vertex RGB Gouraud, 0x56/0x54 vertex cache); the 8-bit
palettized form is only a fallback for cores without `OF_HW_GPU_VCOLOR`.

The runtime is the standard os30 of SDK 0.9.10 (the Half-Life profile). It has
no texture mirroring, texel*C+D combiner or VI filter: `gfx_gpu.c` samples
pre-mirrored texture copies and draws the HILITE combiner in two passes with
the 0x60 fragment state (README "Runtime"). `gfx_gpu.c` has no PGO profile
any more (`src/sm64/pgo/README.txt`); `gfx_pc.c` keeps its frozen profile, so
any change to `gfx_pc.c` needs a new one. Run
`python3 tools/check_sm64_optimization.py --sanitize` after renderer changes.

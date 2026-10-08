Frozen renderer edge profiles

These two GCC 13.2 gcda files are required source-build inputs for the qualified
normal Pocket build (PROFILE=0 PERF_DIAG=0 GEOMETRY=1 GEOMETRY_REFERENCE=0).
They contain measured execution counters, not ROM assets or executable code.
Only gfx_pc.c and gfx_gpu.c consume them. Diagnostic and UART profiler builds
do not use them; missing or stale data intentionally fails the normal build.

The long nested training path is an opaque GCC auxiliary filename identity.
It must remain unchanged because GCC hashes it into static-function profile
IDs. The compiler reads files below this checkout's local pgo/ directory; it
does not need the original /home/alberto directory. Build outputs remain in
the current object tree. The Makefile retains the exact compiler options
used for the qualified rebuild, including its profile dump option.

Build from the repository root using the existing SDK Docker/GCC 13.2 path:
  make -C src/sm64 -j4 PROFILE=0 PERF_DIAG=0 "$(pwd)/.obj/sm64/app.elf"

SHA-256 (files below home/.../gfx/):
  gfx_pc.gcda  ca5606e96b8c9e42cd7a534e0790d011e7ad2b98ec561b9b1c57496400236743
  gfx_gpu.gcda aa1fb6f70b62567dbfd7933d3f1dcf2f20f22cebd690a72adce42c9bee90d5fe
Qualified normal ELF:
  fff132a5ee34d625a279fbf612e4abe54faa122fe519b386130f5ee230dfe63b

Provenance in the companion openfpgaCore repository:
  docs/measurements/os30-fps25-20261005/phase10/renderer-pgo-v1/profile-data/
  docs/measurements/os30-fps25-20261005/phase10/renderer-pgo-delivery-v7/prepared.json
  docs/measurements/os30-fps25-20261005/phase10/renderer-pgo-delivery-v7/rebuild-proof.json
  docs/measurements/os30-fps25-20261005/phase10/renderer-pgo-coupled-v1/manifest.json

The files match the original measured profiles byte for byte. Training and
evaluation use the same deterministic 721-frame Bob-omb workload; reported
improvements are in-sample model results, not measured Pocket FPS. The GCC
freestanding stream retains runs=0 and sum_max=0; no counters or summaries
were edited. The normal executable contains no training instrumentation.
The portable ordinary build reproduced both renderer objects and the full
ELF exactly. Separate coupled RTL checks compared 16 warm/cold color/depth
buffers. Other levels do not have a new full-game equivalence proof.

Source or compiler changes require fresh matching profiles and qualification;
do not suppress coverage-mismatch or missing-profile errors to reuse them.

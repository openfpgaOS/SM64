Frozen renderer edge profiles

This GCC 13.2 gcda file is a required source-build input for the normal Pocket
build (PROFILE=0 PERF_DIAG=0 GEOMETRY=1 GEOMETRY_REFERENCE=0). It contains
measured execution counters, not ROM assets or executable code. Only gfx_pc.c
consumes it.

gfx_gpu.c no longer has a profile (2026-12-10). SDK 0.9.10 changed of_gpu.h,
which gfx_gpu.c inlines, and the renderer changed for the os30 image of that
SDK (mirror copies, HILITE passes), so its frozen profile stopped matching
(-Werror=coverage-mismatch). Its gcda file was removed and gfx_gpu.c builds
at plain -O3 until a new profile is trained on the new image. The simulated
CPU cost of that is about 0.3-0.8% of a gameplay frame (qsim estimate).

Diagnostic and UART profiler builds do not use the profile; missing or stale
data intentionally fails the normal build.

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
               (removed 2026-12-10, see above)
Qualified normal ELF of the 0.9.9 runtime (both profiles):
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

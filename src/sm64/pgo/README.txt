Execution profile of the whole game

pgo/sm64-profile/ holds GCC 13.2 counter files (.gcda), one per source file. The normal Pocket build (PROFILE=0
PERF_DIAG=0 GEOMETRY=1 GEOMETRY_REFERENCE=0) compiles every file with its counters: GCC then knows which branches are
taken, which functions are hot and which code hardly ever runs. The files contain execution counts, no ROM assets and
no executable code. They replace the profile that covered gfx_pc.c alone.

Training: the app simulator (qsim, os30 model) plays 1,200 pictures in each of eleven levels with sound: 4, 5, 6, 8, 9,
13, 16, 17, 22, 23, 30. The buttons run, jump, turn, punch and move the camera.
Test: levels 7, 10, 12, 14 and 24, which the training did not use, with other buttons.

Effect in the test levels, CPU cycles per picture in the simulator's os30 model, against the build with the old profile
of gfx_pc.c: see the openfpgaCore performance search, RESULTS.md, entry T71. All pixels are the same.

The object names in the counter files start with /sm64-profile/, a made-up path. GCC mixes the object name into the
profile IDs of static functions; training and use both pass this name with -dumpdir, so a build gives the same code in
any folder. No such folder is needed.

After a change of the source: a changed function is compiled without its counters and GCC warns about it
(-Wcoverage-mismatch). The code stays correct, only this function loses the gain. Train again after larger changes or
with another compiler version:

  bash tools/pgo/train.sh QSIM APP_PROFILE DATA_DIR

It builds with PGO_TRAIN=1 into .obj/sm64-train (pocket/pgo_train.c prints the counters at the end), plays the levels,
merges the counters and prints the new folder. The simulator needs the level and button settings that come with the
performance search (patches/sm64/training).

make LTO=1 adds link-time optimization (off by default). In the simulator it saves another 1 to 2% of the CPU time with
the same pictures. The display lists that some files declare with another type than they are defined with are the reason
to test it on the device first.

The PROFILE=1, PERF_DIAG=1 and GEOMETRY_REFERENCE=1 builds do not use the profile.

Places of the functions

One picture runs more code than the instruction cache holds (64 KB on os30, 32 KB on MiSTer). With the functions one
behind the other each set of the cache sees three or more busy lines in turn and keeps none of them. function-order.txt
gives every function a place at which most sets see only two; the code that runs once per picture meets in the few other
sets. Functions that never ran fill the gaps, so the program does not grow. The linker uses the file through FUNC_ORDER
(src/sdk/sdk.mk); an SDK without that variable ignores it.

Effect in the simulator, levels 6, 9, 10 and 24, all pictures the same: 1.5% fewer CPU cycles on os30, 0.4 to 1.2% on
MiSTer.

The places belong to this program and compiler. After small changes most of the gain stays (names that no longer exist
are ignored, a function that grew moves its neighbours). After larger ones make a new file: tools/function-order in the
patches of the openfpgaCore performance search, about 15 minutes. The training build (PGO_TRAIN=1) does not use it.

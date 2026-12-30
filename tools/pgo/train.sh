#!/bin/bash
#------------------------------------------------------------------------------
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileType: SOURCE
# SPDX-FileCopyrightText: (c) 2026, ThinkElastic <Think@Elastic.com>
#------------------------------------------------------------------------------
# tools/pgo/train.sh QSIM APP_PROFILE DATA_DIR : make the counter files in src/sm64/pgo again (see README.txt there).
#   QSIM         app simulator that takes level and buttons from SM64_LEVEL and SM64_KEYS
#   APP_PROFILE  its sm64.app
#   DATA_DIR     folder with bank.ofsf (build/pocket/sm64/Assets/sm64/common)
set -euo pipefail
QSIM=$(realpath "$1") APP=$(realpath "$2") DATA=$(realpath "$3")
cd "$(dirname "$0")/../.."
ROOT=$PWD OUT=$PWD/.obj/sm64-train NEW=$PWD/.obj/sm64-profile.$$ JOBS=${JOBS:-4}
LEVELS=${LEVELS:-"9 5 6 8 16 4 13 22 17 30 23"}
# from-to:mask of the buttons, in pictures: run, jump, turn, punch, move the camera
export SM64_KEYS="420-600:11,620-622:200,640-642:200,660-760:1,700-703:10,730-733:10,760-840:5,800-803:20,850-950:9,900-903:10,960-962:100,980-1080:2,1030-1033:10,1100-1190:6"
export SM64_AUDIO=1 RENDERER_PGO_EXPORT=1

make -C src/sm64 -j"$JOBS" PGO_TRAIN=1 "$OUT/app.elf"
play() {
    SM64_LEVEL=$1 "$QSIM" "$OUT/app.elf" --app "$APP" --data-dir "$DATA" --out "$OUT/run-$1" --frames 1200 \
        --quiet --gpu-sched eager --max-insns 60e9 > "$OUT/run-$1.txt" 2>&1
    python3 tools/pgo/gcda.py stream "$OUT/run-$1/pgo-export.txt" "$OUT/$1.stream" "$NEW" > "$OUT/$1.units"
}
export -f play; export QSIM APP DATA OUT NEW
printf '%s\n' $LEVELS | xargs -P "$JOBS" -I{} bash -c 'play {}'
for l in $LEVELS; do
    bash tools/sdk-container.sh riscv64-unknown-elf-gcov-tool merge-stream "$OUT/$l.stream"
done
read -r units < "$OUT/${LEVELS%% *}.units"
python3 tools/pgo/gcda.py finish "$NEW" "$(wc -w <<< "$LEVELS")" "$units"
echo "New counter files: $NEW"
echo "Replace src/sm64/pgo/sm64-profile by this folder, then: make -C src/sm64"

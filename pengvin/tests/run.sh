#!/usr/bin/env bash
# Every test of the port that needs no game. With the title's .exe also: the built mod on its image.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
out=$(mktemp -d); trap 'rm -rf -- "$out"' EXIT
target=${CARGO_TARGET_DIR:-target}/quick
cp -R ../tools/mission-replay "$out/src"
patch -p1 -s -F0 -d "$out/src" <port/upstream.patch
cp port/net_read.h port/saves_folder.h "$out/src/"
inc=(-Iport -Iport/win32 -Isdk/pengvin-mod/include -Isdk/vicehook-flow -I../tools/mission-replay -Itests)
cxx() { g++ -g -w "${inc[@]}" "$@"; }
pids=()
if (( $# )); then cargo build --quiet --profile quick & pids+=($!); fi
cxx -std=c++17 -fsanitize=address,undefined -DMR_SELFTEST "$out/src/MissionReplay.cpp" port/win32.cpp tests/selftest_host.cpp -o "$out/selftest" & pids+=($!)
cxx -std=c++17 -O1 -fsanitize=address,undefined tests/saves_test.cpp -o "$out/saves" & pids+=($!)
cxx -std=c++20 -O1 sdk/vicehook-flow/tests/flow_test.cpp -o "$out/flow" & pids+=($!)
cxx -std=c++20 -O2 tests/load_test.cpp -o "$out/load" & pids+=($!)
cxx -std=c++17 -O1 -c "$out/src/MissionReplay.cpp" -o "$out/1.o" & pids+=($!)
cxx -std=c++20 -O1 -c port/host.cpp -o "$out/2.o" & pids+=($!)
cxx -std=c++20 -O1 -DGetTickCount64=GetTickCount64Real -c port/win32.cpp -o "$out/3.o" & pids+=($!)
cxx -std=c++20 -O1 -c tests/replay_test.cpp -o "$out/4.o" & pids+=($!)
for p in "${pids[@]}"; do wait "$p"; done
cxx "$out"/[1-4].o -o "$out/replay"
(cd ../tools/mission-replay && "$out/selftest")
"$out/flow"
"$out/replay"
"$out/saves"
if (( $# )); then
  "$out/load" "$target/libmission_replay.so" "$1"
fi
echo "all passed"

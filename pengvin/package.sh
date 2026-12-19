#!/usr/bin/env bash
# Builds dist/mission-replay-pengvin.zip: the folder mission-replay for the mods folder of PengVIn.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"
up=../tools
mod=dist/mission-replay
rm -rf dist
mkdir -p "$mod"/{ui,tools,licenses}
cargo build --release --locked
install -m755 "${CARGO_TARGET_DIR:-target}/release/libmission_replay.so" "$mod/"
install -m644 mod.toml ../LICENSE ../README.md ../THIRD_PARTY.md ../CHANGELOG.md "$up/stages/stages.txt" "$mod/"
install -m644 "$up"/mission-replay/ui/*.png "$mod/ui/"
install -m755 tools/get_lists.py "$mod/tools/"
install -m644 "$up/lists/missions.txt" "$up/stages/player_names.txt" "$mod/tools/"
install -m644 licenses/Inter-OFL.txt "$up/mission-replay/third_party/LICENSE-vicehook.txt" "$up/stages/LICENSE-openrage.txt" "$mod/licenses/"
cd dist
python3 -I -m zipfile -c mission-replay-pengvin.zip mission-replay/
rm -rf mission-replay
sha256sum mission-replay-pengvin.zip | tee SHA256SUMS

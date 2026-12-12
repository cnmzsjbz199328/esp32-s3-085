#!/usr/bin/env bash
# Copy the C6 DeskOS files that Star Relay S3 reuses unchanged into the sketch.
#   bash tools/sync_core.sh           copy + write src/C6_SNAPSHOT.txt
#   bash tools/sync_core.sh --check   exit 1 if any reused file differs from the C6 copy
# The C6 sources are found through ./c6-coop-reference (made by the C6 repo's
# Desk/tools/link_coop_s3.py). Never edit the reused files here: change them in
# the C6 repo (shared core: bump the protocol/config version there), then sync.
# S3-specific files (hal/board.h, hal/display_s3.cpp, ui/ui_s3.cpp,
# sys/net_s3.cpp, sys/settings_s3.cpp, ui/home_s3.cpp, the .ino) are not touched.
set -euo pipefail
cd "$(dirname "$0")/.."
REF=c6-coop-reference/C6_FIRMWARE/src
DST=firmware/StarRelayS3/src
[ -d "$REF" ] || { echo "missing $REF (run the C6 repo's Desk/tools/link_coop_s3.py for this project)"; exit 2; }
C6_ROOT=$(cd -P c6-coop-reference/../.. && pwd)
# Reused unchanged from C6 Desk/DeskOS/src (relative paths kept, so includes work as in the C6).
FILES=(
    core/coop/coop_wire.h core/coop/coop_wire.cpp core/coop/coop_config.h core/coop/coop_config.cpp
    core/coop/coop_game.h core/coop/coop_game.cpp core/coop/coop_session.h core/coop/coop_session.cpp
    core/coop/coop_bot.h core/coop/coop_bot.cpp
    core/led_fx.h core/led_fx.cpp core/gesture.h
    hal/buttons.h hal/buttons.cpp hal/leds.h hal/leds.cpp hal/display.h
    ui/ui.h ui/screens.h ui/coop_screen.cpp ui/coop_art.h
    sys/coop_link.h sys/coop_link.cpp sys/net.h sys/settings.h sys/web.h
)
if [ "${1:-}" = "--check" ]; then
    bad=0
    for f in "${FILES[@]}"; do
        if ! cmp -s "$REF/$f" "$DST/$f"; then echo "differs: $f"; bad=1; fi
    done
    [ $bad = 0 ] && echo "all ${#FILES[@]} reused files match the C6 copy" || echo "run: bash tools/sync_core.sh"
    exit $bad
fi
for f in "${FILES[@]}"; do
    mkdir -p "$DST/$(dirname "$f")"
    cp "$REF/$f" "$DST/$f"
done
{
    echo "# Files reused unchanged from the C6 DeskOS (do not edit here; see tools/sync_core.sh)"
    echo "source: $C6_ROOT/Desk/DeskOS/src"
    echo "c6_commit: $(git -C "$C6_ROOT" rev-parse HEAD)"
    if [ -n "$(git -C "$C6_ROOT" status --porcelain -- Desk/DeskOS/src)" ]; then echo "c6_src_dirty: yes"; else echo "c6_src_dirty: no"; fi
    echo "synced: $(date '+%Y-%m-%d %H:%M %Z')"
    echo "coop_core_tree_sha256 (cat core/coop/*.h core/coop/*.cpp): $(cat "$DST"/core/coop/*.h "$DST"/core/coop/*.cpp | shasum -a 256 | cut -d' ' -f1)"
    (cd "$DST" && shasum -a 256 "${FILES[@]}")
} > "$DST/C6_SNAPSHOT.txt"
sed -n 1,6p "$DST/C6_SNAPSHOT.txt"

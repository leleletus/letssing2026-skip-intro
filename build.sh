#!/bin/bash
# Builds the mod from scratch and packs the zip for the SD card.
#   ./build.sh            -> dist/letssing2026_saltar_intro.zip (and dist/atmosphere/...)
#   ./build.sh --static   -> dist-static/: the same mod with its hooks patched into main beforehand (exefs_patches),
#                            for hosts that cannot write code once it is loaded (peanuts-native on Android). Needs the
#                            game's exefs (main, subsdk0, ...) in GAME_EXEFS and python3-lz4 (tools/static_hooks.py)
# Needs: git, make, python3 and devkitA64 with npdmtool (devkitPro; DEVKITPRO defaults to /opt/devkitpro).
set -euo pipefail

EXLAUNCH_URL="${EXLAUNCH_URL:-https://github.com/shadowninja108/exlaunch.git}"   # or a local clone of it
EXLAUNCH_COMMIT="f9f4b0d"
PROGRAM_ID="0100EE4020D18000"

ROOT="$(cd "$(dirname "$0")" && pwd)"
STATIC=0
[ "${1:-}" = "--static" ] && STATIC=1
# --static needs the exefs of update v131072 (main, main.npdm, rtld, sdk, subsdk0) from your own dump, e.g. extracted
# with hactool, or with letssing-port's builder (it takes them from the imported .nup: nximport_cli cat).
if [ "$STATIC" = 1 ] && [ ! -f "${GAME_EXEFS:-}/main" ]; then
  echo "--static needs GAME_EXEFS=<folder with the game's exefs: main, subsdk0, sdk ...> (update v131072)" >&2; exit 1
fi
export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
NPDMTOOL="$(command -v npdmtool || echo "$DEVKITPRO/tools/bin/npdmtool")"

case "$ROOT" in
    *"'"*) echo "The folder path has an apostrophe ($ROOT): exlaunch's Makefile can't build there. Move the folder." >&2
           exit 1 ;;
esac
[ -x "$DEVKITPRO/devkitA64/bin/aarch64-none-elf-gcc" ] || { echo "devkitA64 not found in $DEVKITPRO" >&2; exit 1; }
[ -x "$NPDMTOOL" ] || { echo "npdmtool not found (devkitPro switch-tools)" >&2; exit 1; }

BUILD="$ROOT/build/skipintro"   # the folder name is the module name (crash reports show "skipintro + 0x...")

# Every function the mod imports must exist in the game or the SDK: one declared inside the mod's own namespaces (e.g.
# duo::nn::oe::...) is an import nobody exports, resolves to 0 and crashes the game when called (2026-12-09)
check_imports() {
    local bad
    bad=$("$DEVKITPRO/devkitA64/bin/aarch64-none-elf-nm" -u "$BUILD/$(basename "$BUILD").elf" \
          | awk '{print $2}' | grep -E '^_ZN(3duo|6remote|9companion|6modlog|3net|4lang)[0-9]' || true)
    if [ -n "$bad" ]; then
        echo "ERROR: imports that nothing exports (declared inside the mod's namespaces):" >&2
        echo "$bad" | sed 's/^/  /' >&2
        exit 1
    fi
}
if [ ! -d "$BUILD/.git" ]; then
    mkdir -p "$ROOT/build"
    git clone --quiet "$EXLAUNCH_URL" "$BUILD"
fi
git -C "$BUILD" checkout --quiet --force "$EXLAUNCH_COMMIT"
git -C "$BUILD" clean --quiet -fdx
git -C "$BUILD" apply "$ROOT/exlaunch.patch"
# exlaunch lists its source folders with find, whose order depends on the filesystem: sorted, the link order (and the
# binary) is the same on every machine
sed -i -e 's|^MODULES\t\t:=\t$(shell find $(ROOT_SOURCE) -mindepth 1 -maxdepth 1 -type d)$|MODULES\t\t:=\t$(sort $(shell find $(ROOT_SOURCE) -mindepth 1 -maxdepth 1 -type d))|' \
       -e 's|^SOURCES\t\t:=\t$(foreach module,$(MODULES),$(shell find $(module) -type d))$|SOURCES\t\t:=\t$(foreach module,$(MODULES),$(sort $(shell find $(module) -type d)))|' \
       "$BUILD/misc/mk/common.mk"
# the assembler gets the same path map (its debug info goes into the build id)
sed -i 's|^ASFLAGS\t:=\t-g $(ARCH)$|ASFLAGS\t:=\t-g $(ARCH) $(EXL_ASFLAGS)|' "$BUILD/misc/mk/common.mk"
grep -q 'EXL_ASFLAGS' "$BUILD/misc/mk/common.mk" || { echo "exlaunch's common.mk changed: cannot map ASFLAGS" >&2; exit 1; }
grep -q 'MODULES.*$(sort' "$BUILD/misc/mk/common.mk" && grep -q 'SOURCES.*$(sort $(shell' "$BUILD/misc/mk/common.mk" \
    || { echo "exlaunch's common.mk changed: cannot sort its source folders" >&2; exit 1; }
cp "$ROOT/source/"*.cpp "$ROOT/source/"*.hpp "$BUILD/source/program/"
# no build paths inside the binary: the same mod byte for byte on any machine, and no user folder names in it
PATH_MAP="-ffile-prefix-map=$ROOT=."
if [ "$STATIC" = 1 ]; then
    python3 "$ROOT/tools/static_hooks.py" gen "$ROOT/source" "$GAME_EXEFS" "$BUILD/source/program/exl_static.s"
    make -C "$BUILD" -j"$(nproc)" C_FLAGS="-DEXL_STATIC_HOOKS $PATH_MAP" EXL_ASFLAGS="$PATH_MAP"
    check_imports
    OUT="$ROOT/dist-static/atmosphere/contents/$PROGRAM_ID/exefs"
    rm -rf "$ROOT/dist-static"
    mkdir -p "$OUT"
    cp "$BUILD/deploy/subsdk9" "$OUT/subsdk9"
    "$NPDMTOOL" "$ROOT/npdm/main_npdm.json" "$OUT/main.npdm"
    python3 "$ROOT/tools/static_hooks.py" ips "$ROOT/source" "$GAME_EXEFS" "$BUILD/$(basename "$BUILD").elf" \
        "$ROOT/dist-static/atmosphere/exefs_patches/letssing_mod"
    echo "Done: $ROOT/dist-static"
    exit 0
fi
make -C "$BUILD" -j"$(nproc)" C_FLAGS="$PATH_MAP" EXL_ASFLAGS="$PATH_MAP"
check_imports

OUT="$ROOT/dist/atmosphere/contents/$PROGRAM_ID/exefs"
rm -rf "$ROOT/dist"
mkdir -p "$OUT"
cp "$BUILD/deploy/subsdk9" "$OUT/subsdk9"
"$NPDMTOOL" "$ROOT/npdm/main_npdm.json" "$OUT/main.npdm"
python3 - "$ROOT/dist" <<'PY'
import os, sys, zipfile
dist = sys.argv[1]
with zipfile.ZipFile(os.path.join(dist, 'letssing2026_saltar_intro.zip'), 'w', zipfile.ZIP_DEFLATED) as z:
    for folder, _, files in os.walk(os.path.join(dist, 'atmosphere')):
        z.write(folder, os.path.relpath(folder, dist))
        for name in files:
            z.write(os.path.join(folder, name), os.path.relpath(os.path.join(folder, name), dist))
PY
echo "Done: $ROOT/dist/letssing2026_saltar_intro.zip"

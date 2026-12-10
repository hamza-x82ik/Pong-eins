#!/usr/bin/env bash
# =====================================================================
#  Builds PONG: Human vs Machine for the browser (WebAssembly).
#  Used by GitHub Actions (.github/workflows/deploy.yml). It can also be
#  run on any Linux/macOS machine that already has the Emscripten SDK.
#
#  Steps: 1) download + compile Raylib for the web
#         2) compile and run the automated logic tests (Node.js)
#         3) compile the game into dist/index.html + .js + .wasm
# =====================================================================
set -euo pipefail

RAYLIB_VERSION="${RAYLIB_VERSION:-6.2}"                 # pinned Raylib release tag
RAYLIB_DIR="${RAYLIB_DIR:-build/raylib-${RAYLIB_VERSION}}"
OUT_DIR="${OUT_DIR:-dist}"
RAYLIB_LIB="${RAYLIB_DIR}/src/libraylib.web.a"

echo "== Toolchain =="
command -v emcc >/dev/null || { echo "ERROR: emcc not found. Activate the Emscripten SDK first."; exit 1; }
emcc --version | head -n 1
node --version

# ---------------------------------------------------------------------
echo "== 1/3 Raylib ${RAYLIB_VERSION} for PLATFORM_WEB =="
if [ -f "${RAYLIB_LIB}" ]; then
    echo "Using cached ${RAYLIB_LIB}"
else
    rm -rf "${RAYLIB_DIR}"
    git clone --depth 1 --branch "${RAYLIB_VERSION}" https://github.com/raysan5/raylib.git "${RAYLIB_DIR}"
    # Official Raylib web build (see raylib/src/Makefile, PLATFORM_WEB section)
    make -C "${RAYLIB_DIR}/src" PLATFORM=PLATFORM_WEB RAYLIB_BUILD_MODE=RELEASE -j"$(nproc 2>/dev/null || echo 2)"
fi
test -f "${RAYLIB_LIB}" || { echo "ERROR: ${RAYLIB_LIB} was not produced"; exit 1; }

# Flags shared by the tests and the game
COMMON_FLAGS=(-std=c++17 -O2 -Wall -Wextra -I"${RAYLIB_DIR}/src")
LINK_FLAGS=("${RAYLIB_LIB}" -sUSE_GLFW=3)

# ---------------------------------------------------------------------
echo "== 2/3 Logic self-test =="
mkdir -p build
em++ tests/selftest.cpp -o build/selftest.js "${COMMON_FLAGS[@]}" "${LINK_FLAGS[@]}" -sEXIT_RUNTIME=1
node build/selftest.js      # non-zero exit code (a failed check) stops the script

# ---------------------------------------------------------------------
echo "== 3/3 Game (WebAssembly) =="
rm -rf "${OUT_DIR}"
mkdir -p "${OUT_DIR}"
#  -sUSE_GLFW=3            : window/input layer used by Raylib's PLATFORM_WEB
#  -sINITIAL_MEMORY=64MB   : fixed heap (no growth needed for this game)
#  -sENVIRONMENT=web       : browser only, smaller JavaScript
#  --shell-file            : our custom page around the canvas
#  No -sASYNCIFY / threads : the game uses emscripten_set_main_loop instead,
#                            so it needs no special server headers.
em++ src/pong.cpp -o "${OUT_DIR}/index.html" "${COMMON_FLAGS[@]}" "${LINK_FLAGS[@]}" \
    -sINITIAL_MEMORY=67108864 \
    -sENVIRONMENT=web \
    --shell-file web/shell.html

for file in index.html index.js index.wasm; do
    test -s "${OUT_DIR}/${file}" || { echo "ERROR: missing ${OUT_DIR}/${file}"; exit 1; }
done
# The page must load the game with a RELATIVE path so it works under /pong-claude-code/ or /pong/
# (Emscripten minifies the HTML, so attribute quotes may be removed: src=index.js)
grep -qE "src=[\"']?index\.js" "${OUT_DIR}/index.html" || { echo "ERROR: index.html does not load index.js relatively"; exit 1; }
if grep -qE "(src|href)=[\"']?/" "${OUT_DIR}/index.html"; then echo "ERROR: absolute path found in index.html"; exit 1; fi

echo "== Build complete =="
ls -la "${OUT_DIR}"

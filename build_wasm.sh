#!/usr/bin/env bash
# Çekirdeği WebAssembly'ye derler: web/wasm/harita_core.js + .wasm (Linux/macOS/CI; Windows için build_wasm.ps1).
# em++ PATH'te olmalı (emsdk_env.sh) ya da EMXX ile verilir: EMXX=/yol/em++ ./build_wasm.sh
# Kaynak listesi CMakeLists.txt ve build_wasm.ps1 ile aynı olmalı (yeni .cpp eklenince üçünde de ekle).
set -euo pipefail
cd "$(dirname "$0")"

EMXX="${EMXX:-em++}"
mkdir -p web/wasm
rm -f web/wasm/harita_core.*

"$EMXX" -std=c++17 -O2 -Wall -Wextra -Wpedantic \
    src/shape.cpp src/geometry.cpp src/document.cpp src/editor.cpp src/serialize.cpp \
    src/image.cpp src/image_store.cpp src/sha256.cpp src/suggest.cpp src/bridge.cpp \
    -sMODULARIZE -sEXPORT_NAME=createHarita '-sENVIRONMENT=web,node' \
    -sALLOW_MEMORY_GROWTH '-sEXPORTED_RUNTIME_METHODS=ccall,HEAPU8' \
    -o web/wasm/harita_core.js

test -f web/wasm/harita_core.wasm || { echo "emcc başarısız: .wasm üretilmedi" >&2; exit 1; }
echo "Tamam: web/wasm/harita_core.js"

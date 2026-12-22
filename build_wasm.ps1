# Cekirdegi WebAssembly'ye derler: web\wasm\harita_core.js + .wasm
# emsdk yolu farkliysa: $env:EMSDK = 'D:\yol\emsdk'
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot

$emsdk = if ($env:EMSDK) { $env:EMSDK } else { 'C:\Projeler\emsdk' }
# emcc'yi tam yoluyla cagiriyoruz: emsdk_env betigi her kabukta PATH'i ayarlamiyor
$emcc = "$emsdk\upstream\emscripten\em++.exe"
if (-not (Test-Path $emcc)) { throw "emcc bulunamadi: $emcc" }
$env:EM_CONFIG = "$emsdk\.emscripten"

New-Item -ItemType Directory -Force web\wasm | Out-Null
Remove-Item web\wasm\harita_core.* -ErrorAction SilentlyContinue
$sources = 'src\shape.cpp', 'src\geometry.cpp', 'src\document.cpp', 'src\editor.cpp', 'src\serialize.cpp', 'src\image.cpp', 'src\image_store.cpp', 'src\sha256.cpp', 'src\suggest.cpp', 'src\bridge.cpp'

# emcc uyarilari stderr'e yazar; basariyi cikis koduna bakarak anliyoruz
$ErrorActionPreference = 'Continue'
& $emcc -std=c++17 -O2 -Wall -Wextra -Wpedantic @sources `
    -sMODULARIZE -sEXPORT_NAME=createHarita '-sENVIRONMENT=web,node' `
    -sALLOW_MEMORY_GROWTH '-sEXPORTED_RUNTIME_METHODS=ccall,HEAPU8' `
    -o web\wasm\harita_core.js
if ($LASTEXITCODE -ne 0 -or -not (Test-Path web\wasm\harita_core.wasm)) { throw "emcc basarisiz ($LASTEXITCODE)" }
Write-Host 'Tamam: web\wasm\harita_core.js'




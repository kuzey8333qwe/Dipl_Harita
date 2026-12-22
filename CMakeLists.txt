cmake_minimum_required(VERSION 3.20)
project(dipl_harita LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
  add_compile_options(/W4 /permissive- /utf-8)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Çekirdek: ekrandan, dosyadan ve tarayıcıdan bağımsız mantık.
# Adım 3'te aynı kod WebAssembly'ye derlenecek.
add_library(harita_core STATIC
  src/shape.cpp
  src/geometry.cpp
  src/document.cpp
  src/editor.cpp
  src/serialize.cpp
  src/image.cpp
  src/image_store.cpp
  src/sha256.cpp
  src/suggest.cpp
  src/bridge.cpp
)
target_include_directories(harita_core PUBLIC src)

# Testler: dış kütüphane kullanmayan küçük bir test düzeni (tests/mini_test.hpp)
enable_testing()
add_executable(harita_tests
  tests/test_main.cpp
  tests/test_shape.cpp
  tests/test_document.cpp
  tests/test_edit.cpp
  tests/test_invariants.cpp
  tests/test_arrow.cpp
  tests/test_geometry.cpp
  tests/test_hit.cpp
  tests/test_editor.cpp
  tests/test_bridge.cpp
  tests/test_load.cpp
  tests/test_serialize.cpp
  tests/test_image_ref.cpp
  tests/test_image.cpp
  tests/test_sha256.cpp
  tests/test_suggest.cpp
)
target_link_libraries(harita_tests PRIVATE harita_core)
add_test(NAME harita_tests COMMAND harita_tests)

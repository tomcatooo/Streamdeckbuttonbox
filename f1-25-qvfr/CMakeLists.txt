# F1 25 for Sim-QVFR (a community mod). Build on Windows with Visual Studio 2022+ and CMake 3.21+:
#   cmake -S . -B build -A x64
#   cmake --build build --config Release --target sqvfr_mod_zip_f125
# The zip (build/sqvfr-mod-f1-25-qvfr-<version>.zip) is what you drop on the Sim-QVFR launcher; or point developer
# mode at build/mods/Release (see README.md).
cmake_minimum_required(VERSION 3.21)
project(sqvfr_f125_mod CXX)

# The Sim-QVFR SDK's MIT headers and CMake helper, vendored from sqvfr-sdk-2.0.3 (sdk/VERSION).
include(${CMAKE_CURRENT_LIST_DIR}/sdk/cmake/SqvfrMod.cmake)

sqvfr_add_mod(f125
  SOURCES src/f125_mod.cpp
  MANIFEST ${CMAKE_CURRENT_LIST_DIR}/mod.json
  SETTINGS ${CMAKE_CURRENT_LIST_DIR}/settings.json)
target_link_libraries(sqvfr_mod_f125 PRIVATE bcrypt)

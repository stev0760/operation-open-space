cmake_minimum_required(VERSION 3.20)
project(open_space LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(IS_WERROR "Treat warnings as errors" ON)
# The opl3 music synth (ADR 0011 decision 3): the Nuked OPL3 chip emulator (third_party/nuked-opl3,
# LGPL-2.1-or-later, built as the C library nukedopl3) under the port's own General MIDI voice
# driver, with the Fat Man 2-operator bank (third_party/fatman-2op, MIT). OFF builds the stub
# make_opl3 (returns nullptr) and does not compile nukedopl3.
# CMakePresets.json sets it ON in every preset, so a build directory whose cache still holds the
# stage 2 OFF picks it up on its next preset configure; -DIS_OPL3=OFF on the command line wins
# (M7 s2b fixer).
option(IS_OPL3 "Build the opl3 music synth (Nuked OPL3 + the Fat Man bank)" ON)
set(IS_ORIGINAL_DIR "${CMAKE_SOURCE_DIR}/work/extracted/game" CACHE PATH
    "Expanded original game files, read by the golden tests (skipped when absent)")
set(IS_ASSETS_DIR "${CMAKE_SOURCE_DIR}/work/assets" CACHE PATH
    "isre res output, the reference for the golden tests (skipped when absent)")

add_compile_options(-Wall -Wextra -Wpedantic $<$<BOOL:${IS_WERROR}>:-Werror>)
# Debug builds, the Windows ones included, check every index and dereference the standard
# library can check (std::array, std::vector, std::string, std::optional, smart pointers): a
# violation aborts with a message instead of reading a neighbour.
add_compile_definitions($<$<CONFIG:Debug>:_GLIBCXX_ASSERTIONS>)
# The checked builds. Preset host-san: the native tests under the address, leak and
# undefined-behaviour sanitizers, with the standard library's debug mode; any finding ends the
# test run with a stack trace. Preset mingw-x64-san: MinGW has no sanitizer runtime, so the
# Windows build compiles the undefined-behaviour checks as traps (no address or leak check): a
# finding in the sources only a Windows build compiles stops the test run there.
option(IS_SANITIZE "Build the tests with the sanitizers the target supports" OFF)
if(IS_SANITIZE)
  if(WIN32)
    add_compile_options(-fsanitize=undefined,float-cast-overflow -fno-sanitize=vptr
                        -fsanitize-undefined-trap-on-error)
  else()
    add_compile_options(-fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all
                        -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined,float-cast-overflow)
  endif()
  add_compile_definitions(_GLIBCXX_DEBUG _GLIBCXX_DEBUG_PEDANTIC)
endif()
if(WIN32)
  add_compile_definitions(UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0601)
  add_link_options(-static -static-libgcc -static-libstdc++)
endif()

enable_testing()
if(IS_OPL3)
  enable_language(C)
  add_subdirectory(third_party/nuked-opl3)
endif()
add_subdirectory(src)
add_subdirectory(tests)
if(WIN32)
  add_subdirectory(tools)
endif()

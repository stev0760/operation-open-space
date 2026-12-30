# The helpers every layer uses (src/base/): headers, and the bodies that are not inline.
file(GLOB IS_BASE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/base/*.cpp)
add_library(isbase STATIC ${IS_BASE_SOURCES})
target_include_directories(isbase PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# The Win32 layer's own sources (src/platform/); the host build compiles them empty.
file(GLOB IS_PLATFORM_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/platform/*.cpp)
add_library(isplatform STATIC ${IS_PLATFORM_SOURCES})
target_link_libraries(isplatform PUBLIC isbase)
if(WIN32)
  target_link_libraries(isplatform PUBLIC user32 comdlg32 winmm)
endif()

# Portable readers for the original's file formats (no Win32 dependency). Every
# formats/*.cpp belongs to the library, so parallel work never edits this file.
file(GLOB IS_FORMATS_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/formats/*.cpp)
add_library(isformats STATIC ${IS_FORMATS_SOURCES})
target_include_directories(isformats PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(isformats PUBLIC isbase)

# The asset store over the user's original files (ADR 0002); portable as well.
file(GLOB IS_ASSETS_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/assets/*.cpp)
if(IS_ASSETS_SOURCES)
  add_library(isassets STATIC ${IS_ASSETS_SOURCES})
  target_link_libraries(isassets PUBLIC isformats)
endif()

# INSPACE.INI for the port (ADR 0004); portable.
file(GLOB IS_SETTINGS_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/settings/*.cpp)
if(IS_SETTINGS_SOURCES)
  add_library(issettings STATIC ${IS_SETTINGS_SOURCES})
  target_link_libraries(issettings PUBLIC isformats)
endif()

# The shell (M2): the portable parts of the game loop, state machine, command tables and
# geometry live in shell/*.cpp and are tested on the host. The Win32 program is app/*.cpp.
file(GLOB IS_SHELL_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/shell/*.cpp)
if(IS_SHELL_SOURCES)
  add_library(isshell STATIC ${IS_SHELL_SOURCES})
  target_link_libraries(isshell PUBLIC isformats)
  foreach(_dep isassets issettings)
    if(TARGET ${_dep})
      target_link_libraries(isshell PUBLIC ${_dep})
    endif()
  endforeach()
endif()
# The debug run's portable part (ADR 0018): the script, its events, the drivers, the record, the loop on
# the manual clock and the state log. Of the World it uses the headers alone and links no library: what
# takes a routine of src/world is asked by src/app and handed in.
file(GLOB IS_DEBUG_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/debug/*.cpp)
add_library(isdebug STATIC ${IS_DEBUG_SOURCES})
target_link_libraries(isdebug PUBLIC isformats isshell)
# The door that answers from a script (platform/scripted_dialogs_win32.h).
target_link_libraries(isplatform PUBLIC isdebug)
# The renderer (ADR 0006, ADR 0007): palette, surface, images, font and presenter. The portable
# parts build and are tested on the host; the GDI parts are guarded by _WIN32.
file(GLOB IS_GFX_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/gfx/*.cpp)
if(IS_GFX_SOURCES AND TARGET isshell)
  add_library(isgfx STATIC ${IS_GFX_SOURCES})
  target_link_libraries(isgfx PUBLIC isformats isshell)
  if(TARGET isassets)
    target_link_libraries(isgfx PUBLIC isassets)
  endif()
  if(WIN32)
    target_link_libraries(isgfx PUBLIC gdi32)
  endif()
endif()
# The intro (state 0): the phase logic, texts and bolt are portable and tested on the
# host; the GDI canvas is guarded by _WIN32.
file(GLOB IS_INTRO_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/intro/*.cpp)
if(IS_INTRO_SOURCES AND TARGET isgfx)
  add_library(isintro STATIC ${IS_INTRO_SOURCES})
  target_link_libraries(isintro PUBLIC isshell isgfx isformats)
endif()
# The parts that hook into the program from outside src/app: the dialogs, the help
# window and the briefing. Each directory is a library of its *.cpp, so parallel work never
# edits this file; src/app/app.h declares their hook points (install_*_hooks).
set(IS_PART_LIBS)
foreach(_part audio dialogs help briefing nav install desk world hud hall)
  file(GLOB _part_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/${_part}/*.cpp)
  if(_part_sources AND TARGET isgfx)
    add_library(is${_part} STATIC ${_part_sources})
    target_link_libraries(is${_part} PUBLIC isshell isgfx isformats)
    foreach(_dep isassets issettings isintro isaudio)
      if(TARGET ${_dep} AND NOT _dep STREQUAL is${_part})  # isaudio: built first (audio), linked by the parts
        target_link_libraries(is${_part} PUBLIC ${_dep})
      endif()
    endforeach()
    if(WIN32)
      target_link_libraries(is${_part} PUBLIC gdi32 user32 comdlg32 shell32 winmm)
    endif()
    list(APPEND IS_PART_LIBS is${_part})
  endif()
endforeach()
# The soundfont music synth (ADR 0011 decision 3) includes TinySoundFont (third_party/tsf, MIT);
# src/audio/tsf_impl.cpp holds its implementation, apart from the port's own code. The checked
# build exempts that one file from the shift check: tsf.h shifts a negative generator amount
# left (tsf_region_operator), which C++17 leaves undefined and every compiler in use computes as
# two's complement; the file is kept as upstream ships it (third_party/tsf/README.md).
if(TARGET isaudio)
  target_include_directories(isaudio PRIVATE ${CMAKE_SOURCE_DIR}/third_party/tsf)
  if(IS_SANITIZE)
    set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/audio/tsf_impl.cpp
                                PROPERTIES COMPILE_OPTIONS "-fno-sanitize=shift")
  endif()
endif()
# The opl3 music synth (ADR 0011 decision 3). The Fat Man bank (third_party/fatman-2op, MIT) is
# embedded from its .wopl at configure time as a byte array in a generated header under the build
# directory (src/audio/opl3_bank.cpp includes it), so the .wopl stays the one copy in the tree;
# editing it re-runs the configure step. IS_OPL3 (top-level option) links the Nuked OPL3 library
# and defines IS_OPL3=1; OFF defines IS_OPL3=0 and leaves nukedopl3 unbuilt, so
# music_opl3.cpp builds its stub (the bank and the voice driver are portable and build either way).
if(TARGET isaudio)
  set(_wopl ${CMAKE_SOURCE_DIR}/third_party/fatman-2op/fatman-2op.wopl)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_wopl})
  file(READ ${_wopl} _wopl_hex HEX)
  string(LENGTH "${_wopl_hex}" _wopl_len)
  math(EXPR _wopl_len "${_wopl_len} / 2")
  string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _wopl_bytes "${_wopl_hex}")
  string(REGEX REPLACE "(0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,)" "\\1\n" _wopl_bytes "${_wopl_bytes}")
  file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/generated/audio/fatman_2op_wopl.h CONTENT
"// Generated by src/CMakeLists.txt from third_party/fatman-2op/fatman-2op.wopl. Do not edit.
#pragma once
#include <cstddef>
#include <cstdint>
namespace is::audio::music::embedded {
inline constexpr std::size_t kFatman2opWoplSize = ${_wopl_len};
inline constexpr std::uint8_t kFatman2opWopl[] = {
${_wopl_bytes}};
}  // namespace is::audio::music::embedded
" @ONLY)
  target_include_directories(isaudio PRIVATE ${CMAKE_BINARY_DIR}/generated)
  if(IS_OPL3)
    target_link_libraries(isaudio PUBLIC nukedopl3)
    target_compile_definitions(isaudio PUBLIC IS_OPL3=1)
  else()
    target_compile_definitions(isaudio PUBLIC IS_OPL3=0)
  endif()
endif()
# The game-start flow hands Navigation Enter's directory to the briefing (src/dialogs/hooks.cpp).
if(TARGET isdialogs AND TARGET isnav AND TARGET isbriefing)
  target_link_libraries(isdialogs PUBLIC isnav isbriefing)
endif()
# The world (src/world) walks the directory through the Walker and draws the icon
# placeholder (isnav); the HUD (src/hud) draws the world; the briefing reads the World's icon
# records (ADR 0012 consequences, ADR 0013).
if(TARGET isworld AND TARGET isnav)
  target_link_libraries(isworld PUBLIC isnav)
endif()
if(TARGET ishud AND TARGET isworld)
  target_link_libraries(ishud PUBLIC isworld)
endif()
# The desk monitor's progress lines of a restored game (briefing/save_text.h desk_progress).
if(TARGET isdesk AND TARGET isbriefing)
  target_link_libraries(isdesk PUBLIC isbriefing)
endif()
if(TARGET isbriefing AND TARGET isworld)
  target_link_libraries(isbriefing PUBLIC isworld)
  # The world's hooks read the briefing's wave number DGROUP:0x91f8 (briefing::wave); CMake
  # repeats the static libraries of a cycle on the link line.
  target_link_libraries(isworld PUBLIC isbriefing)
endif()
# The Hall of Justice (src/hall) draws through the desk's canvas and reads the World
# and the briefing's formatter; the HUD's hooks hand it the player's ship look (hall/hooks.h
# Program::ship_look).
if(TARGET ishall)
  foreach(_dep isworld isdesk isbriefing)
    if(TARGET ${_dep})
      target_link_libraries(ishall PUBLIC ${_dep})
    endif()
  endforeach()
  if(TARGET ishud)
    target_link_libraries(ishud PUBLIC ishall)
  endif()
endif()
if(WIN32)
  file(GLOB IS_APP_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/app/*.cpp)
  if(IS_APP_SOURCES AND TARGET isshell)
    # The application manifest (per-monitor DPI awareness v2, ADR 0006 decision 4) goes in
    # through app/inspace.rc.
    enable_language(RC)
    add_executable(inspace WIN32 ${IS_APP_SOURCES} ${CMAKE_CURRENT_SOURCE_DIR}/app/inspace.rc)
    target_link_libraries(inspace PRIVATE ${IS_PART_LIBS} isshell isdebug isplatform gdi32 user32 shell32 ole32 winmm)
    if(TARGET isgfx)
      target_link_libraries(inspace PRIVATE isgfx)
    endif()
    if(TARGET isintro)
      target_link_libraries(inspace PRIVATE isintro)
    endif()
    if(TARGET isaudio)
      target_link_libraries(inspace PRIVATE isaudio)
    endif()
    target_link_options(inspace PRIVATE -municode)
  endif()
endif()

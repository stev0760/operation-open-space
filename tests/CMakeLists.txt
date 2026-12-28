# Every test_*.cpp joins the one test executable, so parallel work never edits this file.
file(GLOB IS_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/test_*.cpp)
add_executable(is_tests ${IS_TEST_SOURCES})
target_link_libraries(is_tests PRIVATE isformats)
foreach(_dep isplatform isassets issettings isshell isgfx isintro isdialogs ishelp isbriefing isnav isinstall isdesk isaudio isworld ishud ishall)
  if(TARGET ${_dep})
    target_link_libraries(is_tests PRIVATE ${_dep})
  endif()
endforeach()
target_include_directories(is_tests PRIVATE ${CMAKE_SOURCE_DIR}/third_party/doctest ${CMAKE_CURRENT_SOURCE_DIR})

# Golden tests read the original files and the isre outputs. Under Wine, drive Z: is /.
if(CMAKE_CROSSCOMPILING)
  set(_z "Z:")
endif()
# Under Wine the tests run on a display of their own (xvfb-run), never on the desktop's: a
# test's windows do not appear in the user's session, and the result does not depend on the
# desktop's screen. -DIS_TEST_HEADLESS=OFF puts them on the session's display. RandR is off so
# that Wine reads the X screen's own size: Xvfb 26.1 reports a RandR output of 1280x1024
# whatever the screen is (oracle/env.sh). [DESIGN]
if(CMAKE_CROSSCOMPILING)
  option(IS_TEST_HEADLESS "Run the Windows tests through xvfb-run, off the desktop's display" ON)
  find_program(IS_XVFB_RUN NAMES xvfb-run)
endif()
if(CMAKE_CROSSCOMPILING AND IS_TEST_HEADLESS AND IS_XVFB_RUN AND CMAKE_CROSSCOMPILING_EMULATOR)
  add_test(NAME is_tests COMMAND ${IS_XVFB_RUN} -a -s "-screen 0 1280x1024x24 -nolisten tcp -extension RANDR"
           ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:is_tests>)
else()
  add_test(NAME is_tests COMMAND is_tests)
endif()
set(_is_test_env "IS_ORIGINAL_DIR=${_z}${IS_ORIGINAL_DIR};IS_ASSETS_DIR=${_z}${IS_ASSETS_DIR}")
# The registered golden (tests/test_edition.cpp) runs only when the configure line names a
# registered install: -DIS_REGISTERED_DIR=<dir with INSPACE.EXE and INSPACE.INI> (ADR 0008).
if(IS_REGISTERED_DIR)
  list(APPEND _is_test_env "IS_REGISTERED_DIR=${_z}${IS_REGISTERED_DIR}")
endif()
# Under Wine the tests run in the project's own prefix, never in the user's: the test presets
# name it, and so does the test itself, so that a bare `ctest` in a build directory cannot
# fall back to the default prefix.
if(CMAKE_CROSSCOMPILING)
  list(APPEND _is_test_env "WINEPREFIX=${CMAKE_SOURCE_DIR}/work/wine/ctest" "WINEDEBUG=-all")
  # Wine makes the prefix but not the folder it stands in, which a fresh clone lacks.
  file(MAKE_DIRECTORY "${CMAKE_SOURCE_DIR}/work/wine")
  # A new prefix asks to install Mono and Gecko where the system has neither, and under xvfb
  # nobody answers: the first run then waits five minutes. The tests load neither library.
  list(APPEND _is_test_env "WINEDLLOVERRIDES=mscoree,mshtml=d")
endif()
set_tests_properties(is_tests PROPERTIES ENVIRONMENT "${_is_test_env}")

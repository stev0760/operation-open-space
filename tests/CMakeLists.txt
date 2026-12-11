# Every test_*.cpp joins the one test executable, so parallel work never edits this file.
file(GLOB IS_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/test_*.cpp)
add_executable(is_tests ${IS_TEST_SOURCES})
target_link_libraries(is_tests PRIVATE isformats)
foreach(_dep isassets issettings isshell isgfx isintro isdialogs ishelp isbriefing isnav isinstall isdesk isaudio isworld ishud ishall)
  if(TARGET ${_dep})
    target_link_libraries(is_tests PRIVATE ${_dep})
  endif()
endforeach()
target_include_directories(is_tests PRIVATE ${CMAKE_SOURCE_DIR}/third_party/doctest ${CMAKE_CURRENT_SOURCE_DIR})

# Golden tests read the original files and the isre outputs. Under Wine, drive Z: is /.
if(CMAKE_CROSSCOMPILING)
  set(_z "Z:")
endif()
add_test(NAME is_tests COMMAND is_tests)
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
endif()
set_tests_properties(is_tests PROPERTIES ENVIRONMENT "${_is_test_env}")

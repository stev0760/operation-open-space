# A Wine prefix for the program's debug runs (ADR 0018), which need no display: Wine's own driver
# "null" stands in for the X server. Read by tests/debug_run_test.cmake, and run by
# tools/debug/run.sh as
#
#   cmake -DIS_WINE=<the wine program> -DIS_PREFIX=<directory> -P cmake/debug-prefix.cmake

# Makes the prefix if it is not there yet, and names it and the settings of every Wine process in
# the environment, for the processes the caller starts. Runs side by side wait for the one that
# makes it. A prefix that was cut off half made is made again: the last act leaves the file `made`.
function(is_enter_debug_prefix wine prefix)
  set(ENV{WINEPREFIX} "${prefix}")
  set(ENV{WINEDEBUG} "-all")
  # A new prefix asks to install Mono and Gecko, and nobody answers.
  set(ENV{WINEDLLOVERRIDES} "mscoree,mshtml=d")
  # The driver is the prefix's: with an X driver a run would draw on the session's display.
  unset(ENV{DISPLAY})
  unset(ENV{WAYLAND_DISPLAY})
  file(MAKE_DIRECTORY "${prefix}")
  file(LOCK "${prefix}/made.lock" GUARD FUNCTION TIMEOUT 180)
  if(EXISTS "${prefix}/made")
    return()
  endif()
  get_filename_component(_bin "${wine}" DIRECTORY)
  find_program(_wineserver NAMES wineserver HINTS "${_bin}" NO_CACHE REQUIRED)
  foreach(_step IN ITEMS "wineboot;-i" "reg;add;HKCU\\Software\\Wine\\Drivers;/v;Graphics;/d;null;/f")
    execute_process(COMMAND "${wine}" ${_step} RESULT_VARIABLE _code OUTPUT_VARIABLE _said ERROR_VARIABLE _said TIMEOUT 120)
    if(NOT _code EQUAL 0)
      message(FATAL_ERROR "the Wine prefix ${prefix} cannot be made: ${_step}: ${_code}\n${_said}")
    endif()
  endforeach()
  # A session reads the driver when it starts, so the one that set it ends; -k fails when it has ended.
  execute_process(COMMAND "${_wineserver}" -k OUTPUT_QUIET ERROR_QUIET TIMEOUT 60)
  execute_process(COMMAND "${_wineserver}" -w OUTPUT_QUIET ERROR_QUIET TIMEOUT 60)
  file(TOUCH "${prefix}/made")
endfunction()

if(CMAKE_SCRIPT_MODE_FILE STREQUAL CMAKE_CURRENT_LIST_FILE)
  if(NOT IS_WINE OR NOT IS_PREFIX)
    message(FATAL_ERROR "IS_WINE and IS_PREFIX are not both given")
  endif()
  is_enter_debug_prefix("${IS_WINE}" "${IS_PREFIX}")
endif()
